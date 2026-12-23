#include "EmbeddedDxc.hpp"
#include "../project/dev/desktop/native-inspection/inprocess/ManagedCache.hpp"
#include <bcrypt.h>
#include <dxc/dxcapi.h>
#include <wrl/client.h>
#include <array>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace wuwa_embedded_dxc {
std::vector<char> compile(const std::filesystem::path& compiler,std::string_view source,
    const wchar_t* entry,const wchar_t* target){
    struct Module {
        HMODULE handle;
        ~Module(){if(handle)FreeLibrary(handle);}
    } module{LoadLibraryExW(compiler.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32)};
    if(!module.handle)throw std::runtime_error("DXC load failed");
    const auto create=reinterpret_cast<DxcCreateInstanceProc>(GetProcAddress(module.handle,"DxcCreateInstance"));
    Microsoft::WRL::ComPtr<IDxcCompiler3> dxc;
    if(!create||FAILED(create(CLSID_DxcCompiler,IID_PPV_ARGS(dxc.GetAddressOf()))))
        throw std::runtime_error("DXC compiler unavailable");
    const DxcBuffer buffer{source.data(),source.size(),DXC_CP_UTF8};
    const wchar_t* args[]{L"-E",entry,L"-T",target,L"-O3",L"-WX"};
    Microsoft::WRL::ComPtr<IDxcResult> result;
    HRESULT status{};
    if(FAILED(dxc->Compile(&buffer,args,static_cast<UINT>(std::size(args)),nullptr,IID_PPV_ARGS(result.GetAddressOf())))||
        !result||FAILED(result->GetStatus(&status)))throw std::runtime_error("DXC invocation failed");
    if(FAILED(status)){
        Microsoft::WRL::ComPtr<IDxcBlobUtf8> errors;
        if(SUCCEEDED(result->GetOutput(DXC_OUT_ERRORS,IID_PPV_ARGS(errors.GetAddressOf()),nullptr))&&errors)
            throw std::runtime_error(errors->GetStringPointer());
        throw std::runtime_error("DXC rejected shader");
    }
    Microsoft::WRL::ComPtr<IDxcBlob> object;
    if(FAILED(result->GetResult(object.GetAddressOf()))||!object||!object->GetBufferSize())
        throw std::runtime_error("DXC shader bytecode absent");
    const auto* bytes=static_cast<const char*>(object->GetBufferPointer());
    return {bytes,bytes+object->GetBufferSize()};
}
namespace {
constexpr char expected[]="9b5e10ed756c461b4ec2c83a99f1d6ace20e97826e9c0b0e966b7b1cd6f2aec6";
std::string hash(const void* bytes,DWORD size){
    BCRYPT_ALG_HANDLE algorithm{};
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("DXC hash provider");
    std::array<unsigned char,32> digest{};
    const auto result=BCryptHash(algorithm,nullptr,0,static_cast<PUCHAR>(const_cast<void*>(bytes)),size,digest.data(),static_cast<ULONG>(digest.size()));
    BCryptCloseAlgorithmProvider(algorithm,0);
    if(result<0)throw std::runtime_error("DXC resource hash");
    std::string text;constexpr char hex[]="0123456789abcdef";
    for(auto byte:digest){text+=hex[byte>>4];text+=hex[byte&15];}
    return text;
}
bool valid(const std::filesystem::path& path,DWORD size){
    std::error_code error;
    if(!std::filesystem::is_regular_file(path,error)||std::filesystem::file_size(path,error)!=size)return false;
    std::ifstream stream(path,std::ios::binary);
    std::vector<char> data(size);
    return stream.read(data.data(),size)&&hash(data.data(),size)==expected;
}
bool ordinary_dir(const std::filesystem::path& path){
    const auto attrs=GetFileAttributesW(path.c_str());
    return attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_DIRECTORY)&&!(attrs&FILE_ATTRIBUTE_REPARSE_POINT);
}
void prune_stale_dirs(const std::filesystem::path& parent,const wchar_t* prefix,const wchar_t* keep_name){
    std::error_code ec;
    if(!ordinary_dir(parent))return;
    const std::wstring_view pre(prefix),keep(keep_name);
    for(const auto& entry:std::filesystem::directory_iterator(parent,ec)){
        if(ec)break;
        if(!ordinary_dir(entry.path()))continue;
        const auto name=entry.path().filename().wstring();
        if(name.size()<=pre.size()||name.compare(0,pre.size(),pre)!=0||name==keep)continue;
        std::error_code rm_ec;
        std::filesystem::remove_all(entry.path(),rm_ec);
    }
}
}
void prepare_managed(HMODULE self,const std::filesystem::path& addon_directory){
    const auto publish=[&](int id,const std::wstring& relative,const char* expected_hash){
        const auto resource=FindResourceW(self,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
        const auto loaded=resource?LoadResource(self,resource):nullptr;
        const auto size=resource?SizeofResource(self,resource):0;
        const auto bytes=loaded?LockResource(loaded):nullptr;
        // The detailed 3.8 HUD contract is 3.84 MiB; other managed resources retain the 1 MiB budget.
        const auto maximum=id==122?4U*1024U*1024U:1024U*1024U;
        if(size>maximum)throw std::runtime_error("Embedded managed resource exceeds reviewed size limit: "+std::to_string(id));
        if(!bytes||!size||hash(bytes,size)!=expected_hash)throw std::runtime_error("Embedded managed identity mismatch");
        const auto path=addon_directory/L"WuWaCameraData"/relative;
        const auto matches=[&]{std::ifstream file(path,std::ios::binary);std::vector<char> data(size);return file.read(data.data(),size)&&file.peek()==EOF&&hash(data.data(),size)==expected_hash;};
        if(std::filesystem::exists(path)){if(matches())return;throw std::runtime_error("Existing managed cache changed");}
        std::filesystem::create_directories(path.parent_path());
        const auto temporary=path.wstring()+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        HANDLE file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Managed cache temporary file");
        DWORD written{};const bool ok=WriteFile(file,bytes,size,&written,nullptr)&&written==size&&FlushFileBuffers(file);CloseHandle(file);
        if(!ok){DeleteFileW(temporary.c_str());throw std::runtime_error("Managed cache write");}
        if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)){DeleteFileW(temporary.c_str());if(!matches())throw std::runtime_error("Managed cache publication");}
        if(!matches())throw std::runtime_error("Managed cache verification");
    };
    const auto helper=[&](int id,const wchar_t* prefix,const wchar_t* filename,const char* digest){
        const auto folder=wuwa_managed_cache::directory(prefix,digest);
        publish(id,folder+L"/"+filename,digest);
        return folder;
    };
    const auto facing=helper(120,L"managed-facing-",L"WuWaCamera.ManagedFacing.dll","6d43839013b858808a6315133045285d256b2816450654791ac043de9a43e9e0");
    const auto view=helper(121,L"managed-view-",L"WuWaCamera.ManagedViewGuard.dll","b257cab9afb25093811a9a3891e6f4eeefcac4bae6104c6450be713542b56dad");
    const auto hud=helper(122,L"immersive-hud-",L"WuWaCamera.ImmersiveHud.dll","c971f23ae9ffd52f3cbf90e35df73f55a7b87a0c5ff903d2286e7f47a511cc3f");
    publish(123,hud+L"/HudWheel.png","2da04a5427eb409e7539234f7bd13e2621778756288c073d113cedc6b982bb97");
    publish(124,hud+L"/HudDpad.png","4beceacd1d95985900b1cc6e9d397175107b6367651c9cfe3801eaa909451230");
    const auto data_root=addon_directory/L"WuWaCameraData";
    prune_stale_dirs(data_root,L"managed-facing-",facing.c_str());
    prune_stale_dirs(data_root,L"managed-view-",view.c_str());
    prune_stale_dirs(data_root,L"immersive-hud-",hud.c_str());
    // Clean up obsolete standalone diagnostic scripts from previous installations.
    prune_stale_dirs(data_root,L"diagnostics-",L"");
    {
        const auto legacy_cmd=addon_directory/L"Export-WuWaCameraDiagnostics.cmd";
        const auto attrs=GetFileAttributesW(legacy_cmd.c_str());
        if(attrs!=INVALID_FILE_ATTRIBUTES&&!(attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))){
            std::error_code rm_ec;
            std::filesystem::remove(legacy_cmd,rm_ec);
        }
    }
    const auto control=data_root/L"managed-facing-control.txt";
    const char token[]="ENABLE_MANAGED_FACING_02_VERIFIED\r\n";
    HANDLE file=CreateFileW(control.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE){if(GetLastError()==ERROR_FILE_EXISTS)return;throw std::runtime_error("Managed control creation");}
    DWORD written{};const bool ok=WriteFile(file,token,sizeof(token)-1,&written,nullptr)&&written==sizeof(token)-1&&FlushFileBuffers(file);CloseHandle(file);
    if(!ok)throw std::runtime_error("Managed control write");
}
std::filesystem::path prepare(HMODULE self,const std::filesystem::path& addon_directory){
    const auto resource=FindResourceW(self,MAKEINTRESOURCEW(101),MAKEINTRESOURCEW(10));
    const auto loaded=resource?LoadResource(self,resource):nullptr;
    const auto size=resource?SizeofResource(self,resource):0;
    const auto bytes=loaded?LockResource(loaded):nullptr;
    if(!bytes||size!=17987384||hash(bytes,size)!=expected)throw std::runtime_error("Embedded DXC resource identity mismatch");
    const auto directory=addon_directory/L"WuWaCameraData"/L"runtime"/L"dxc-9b5e10ed756c461b";
    std::filesystem::create_directories(directory);
    const auto path=directory/L"WuwaTFR.dxcompiler.dll";
    if(valid(path,size))return directory;
    // Never replace a cache file that may already be loaded by another process.
    if(std::filesystem::exists(path))throw std::runtime_error("Existing embedded DXC cache changed");
    const auto temporary=directory/(L"compiler-"+std::to_wstring(GetCurrentProcessId())+L".tmp");
    HANDLE file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Embedded DXC temporary file");
    DWORD written{};
    const bool success=WriteFile(file,bytes,size,&written,nullptr)&&written==size&&FlushFileBuffers(file);
    CloseHandle(file);
    if(!success){DeleteFileW(temporary.c_str());throw std::runtime_error("Embedded DXC write");}
    if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(temporary.c_str());
        if(!valid(path,size))throw std::runtime_error("Embedded DXC cache publication");
    }
    if(!valid(path,size))throw std::runtime_error("Embedded DXC cache verification");
    prune_stale_dirs(addon_directory/L"WuWaCameraData"/L"runtime",L"dxc-",L"dxc-9b5e10ed756c461b");
    return directory;
}
}
