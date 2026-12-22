#pragma once
#include <Windows.h>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace wuwa_managed_context {
template<class R,class Lookup,class... A> R call(const Lookup& lookup,const char* name,A... args){
    const auto function=reinterpret_cast<R(__cdecl*)(A...)>(lookup(name));
    if(!function)throw std::runtime_error("Managed assembly binding API missing: "+std::string(name));
    return function(args...);
}
template<class Lookup> void bind(const Lookup& lookup,void* image,void* domain,const std::array<void*,3>& images){
    auto* klass=call<void*>(lookup,"mono_class_from_name",image,"WuWaCamera","ManagedCompatibility");
    auto* method=klass?call<void*>(lookup,"mono_class_get_method_from_name",klass,"BindAssemblies",3):nullptr;
    auto* signature=method?call<void*>(lookup,"mono_method_signature",method):nullptr;
    if(!signature||call<int>(lookup,"mono_signature_is_instance",signature)||
       call<uint32_t>(lookup,"mono_signature_get_param_count",signature)!=3||
       call<int>(lookup,"mono_type_get_type",call<void*>(lookup,"mono_signature_get_return_type",signature))!=0x0e)
        throw std::runtime_error("Managed assembly binding signature changed");
    void* cursor{};
    for(size_t i=0;i<3;++i)if(call<int>(lookup,"mono_type_get_type",call<void*>(lookup,"mono_signature_get_params",signature,&cursor))!=0x1c)
        throw std::runtime_error("Managed assembly binding argument changed");
    const auto release=reinterpret_cast<void(__cdecl*)(uint32_t)>(lookup("mono_gchandle_free"));
    if(!release)throw std::runtime_error("Managed assembly binding handle release missing");
    std::array<uint32_t,4> handles{};
    const auto clear=[&]{for(auto handle:handles)if(handle)release(handle);};
    try{
        // Pin actual runtime objects before resolving another object or invoking managed code.
        for(size_t i=0;i<3;++i){
            if(!images[i])throw std::runtime_error("Managed assembly image missing");
            auto* assembly=call<void*>(lookup,"mono_image_get_assembly",images[i]);
            auto* object=assembly?call<void*>(lookup,"mono_assembly_get_object",domain,assembly):nullptr;
            if(!object||!(handles[i]=call<uint32_t>(lookup,"mono_gchandle_new",object,1)))
                throw std::runtime_error("Managed assembly object unavailable");
        }
        std::array<void*,3> args{};
        for(size_t i=0;i<3;++i)args[i]=call<void*>(lookup,"mono_gchandle_get_target",handles[i]);
        void* exception{};
        auto* result=call<void*>(lookup,"mono_runtime_invoke",method,static_cast<void*>(nullptr),args.data(),&exception);
        if(exception||!result||!(handles[3]=call<uint32_t>(lookup,"mono_gchandle_new",result,1)))
            throw std::runtime_error("Managed assembly binding invocation failed");
        auto* pinned=call<void*>(lookup,"mono_gchandle_get_target",handles[3]);
        const auto length=call<int32_t>(lookup,"mono_string_length",pinned);
        const auto* chars=call<const wchar_t*>(lookup,"mono_string_chars",pinned);
        if(!chars||length!=4||std::wstring(chars,4)!=L"PASS")throw std::runtime_error("Managed assembly binding rejected");
        clear();
    }catch(...){clear();throw;}
}
}
