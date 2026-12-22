#pragma once
#ifdef WUWA_DEVELOPER
#include <Windows.h>
#include "NativeHeadMaskState.hpp"
#include <array>
#include <atomic>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <locale>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace wuwa_developer {
enum Control {enabled,forward,right,up,anchor,offset_space,position_amount,smooth_xy,smooth_z,
    pitch,yaw,roll,smooth_rotation,bangs,side,back,tail,decoration,head,unknown,cap_sides,isolate,status_display,near_clip_mode,near_clip_tenths,count};
struct Field {const wchar_t* key;const wchar_t* label;int page,minimum,maximum,step,initial;};
inline constexpr std::array<Field,count> fields{{
    {L"Enabled",L"启用当前角色自定义",0,0,1,1,0},
    {L"ForwardTenthsCm",L"前后偏移（厘米）",0,-500,500,5,0},
    {L"RightTenthsCm",L"左右偏移（厘米）",0,-500,500,5,0},
    {L"UpTenthsCm",L"高度偏移（厘米）",0,-500,500,5,0},
    {L"Anchor",L"锚点：原参考/眼位/颈骨",0,0,2,1,0},
    {L"OffsetSpace",L"偏移方向：水平/最终视线",0,0,1,1,0},
    {L"PositionAmount",L"姿态位置参与程度（%）",0,0,100,5,100},
    {L"SmoothXYMs",L"水平位置平滑（毫秒）",0,0,250,5,0},
    {L"SmoothZMs",L"高度位置平滑（毫秒）",0,0,250,5,0},
    {L"PitchPercent",L"动画俯仰参与程度（%）",1,0,150,5,100},
    {L"YawPercent",L"动画偏航参与程度（%）",1,0,150,5,100},
    {L"RollPercent",L"动画滚转参与程度（%）",1,0,150,5,100},
    {L"RotationSmoothMs",L"动画旋转平滑（毫秒）",1,0,250,5,0},
    {L"BangsExtent",L"刘海隐藏范围",2,0,200,5,100},
    {L"SideExtent",L"侧发隐藏范围",2,0,200,5,100},
    {L"BackExtent",L"后发隐藏范围",2,0,200,5,100},
    {L"TailExtent",L"发尾隐藏范围",2,0,200,5,100},
    {L"DecorationExtent",L"头饰隐藏范围",2,0,200,5,100},
    {L"HeadExtent",L"头脸隐藏范围",2,0,100,5,100},
    {L"UnknownExtent",L"未分类隐藏范围",2,0,100,5,100},
    {L"CapSides",L"补面：关/面1/面2/双面",3,0,3,1,3},
    {L"Isolate",L"仅显示分类：0全部/1至8",3,0,8,1,0},
    {L"StatusDisplay",L"显示实时位置及分类状态",3,0,1,1,1},
    {L"NearClipMode",L"近裁剪模式",1,0,2,1,0},
    {L"NearClipTenthsCm",L"自定义近裁剪（厘米）",1,1,1000,1,20}
}};
inline const wchar_t* field_label(size_t index,int language){
    if(index>=fields.size())return L"";
    const int lang=std::clamp(language,0,5);
    if(lang==0)return fields[index].label;
    static constexpr std::array<std::array<const wchar_t*,5>,count> translations{{
        {L"Enable character custom",L"キャラ別カスタム有効",L"캐릭터 개별 설정 켜기",L"Свои параметры героя",L"啟用目前角色自訂"},
        {L"Forward offset (cm)",L"前後オフセット (cm)",L"앞뒤 오프셋 (cm)",L"Смещение вперёд (см)",L"前後偏移（公分）"},
        {L"Right offset (cm)",L"左右オフセット (cm)",L"좌우 오프셋 (cm)",L"Смещение вправо (см)",L"左右偏移（公分）"},
        {L"Up offset (cm)",L"高さオフセット (cm)",L"높이 오프셋 (cm)",L"Смещение вверх (см)",L"高度偏移（公分）"},
        {L"Anchor: Ref / Eye / Neck",L"基準：既定/目/首",L"기준: 기본/눈/목",L"Опора: баз./глаза/шея",L"錨點：原參考/眼位/頸骨"},
        {L"Offset space: Horiz / View",L"基準軸：水平/最終視線",L"오프셋 축: 수평/시선",L"Ось: горизонт/взгляд",L"偏移方向：水平/最終視線"},
        {L"Pose position blend (%)",L"姿勢位置の反映 (%)",L"자세 위치 반영 (%)",L"Влияние позы (%)",L"姿態位置參與程度（%）"},
        {L"Horizontal smooth (ms)",L"水平位置スムース (ms)",L"수평 위치 스무딩 (ms)",L"Сглаживание XY (мс)",L"水平位置平滑（毫秒）"},
        {L"Vertical smooth (ms)",L"高さ位置スムース (ms)",L"높이 위치 스무딩 (ms)",L"Сглаживание Z (мс)",L"高度位置平滑（毫秒）"},
        {L"Anim pitch blend (%)",L"動作ピッチ反映 (%)",L"동작 피치 반영 (%)",L"Наклон анимации (%)",L"動畫俯仰參與程度（%）"},
        {L"Anim yaw blend (%)",L"動作ヨー反映 (%)",L"동작 요 반영 (%)",L"Поворот анимации (%)",L"動畫偏航參與程度（%）"},
        {L"Anim roll blend (%)",L"動作ロール反映 (%)",L"동작 롤 반영 (%)",L"Крен анимации (%)",L"動畫滾轉參與程度（%）"},
        {L"Anim rot smooth (ms)",L"動作回転スムース (ms)",L"동작 회전 스무딩 (ms)",L"Сглаживание вращ. (мс)",L"動畫旋轉平滑（毫秒）"},
        {L"Bangs hide range",L"前髪の非表示範囲",L"앞머리 숨김 범위",L"Скрытие чёлки",L"瀏海隱藏範圍"},
        {L"Side hair hide range",L"横髪の非表示範囲",L"옆머리 숨김 범위",L"Скрытие бок. волос",L"側髮隱藏範圍"},
        {L"Back hair hide range",L"後髪の非表示範囲",L"뒷머리 숨김 범위",L"Скрытие задн. волос",L"後髮隱藏範圍"},
        {L"Hair tail hide range",L"毛先の非表示範囲",L"머리끝 숨김 범위",L"Скрытие кончиков",L"髮尾隱藏範圍"},
        {L"Headgear hide range",L"頭飾りの非表示範囲",L"머리장식 숨김 범위",L"Скрытие украшений",L"頭飾隱藏範圍"},
        {L"Head/face hide range",L"頭・顔の非表示範囲",L"머리/얼굴 숨김 범위",L"Скрытие головы/лица",L"頭臉隱藏範圍"},
        {L"Unclassified hide range",L"未分類の非表示範囲",L"미분류 숨김 범위",L"Скрытие прочего",L"未分類隱藏範圍"},
        {L"Caps: Off/S1/S2/Both",L"補面：切/面1/面2/両面",L"보정면: 끔/1/2/양면",L"Заглушки: выкл/1/2/обе",L"補面：關/面1/面2/雙面"},
        {L"Isolate part: 0 All / 1-8",L"単独表示：0全て/1〜8",L"단독 표시: 0전체/1~8",L"Изоляция: 0 все / 1-8",L"僅顯示分類：0全部/1至8"},
        {L"Show live pose & mask info",L"リアルタイム状態を表示",L"실시간 위치/분류 표시",L"Показ. статус и маску",L"顯示即時位置及分類狀態"},
        {L"Near clip mode",L"ニアクリップ方式",L"근접 클립 모드",L"Режим ближн. отсеч.",L"近裁剪模式"},
        {L"Custom near clip (cm)",L"カスタム近裁剪 (cm)",L"사용자 근접 클립 (cm)",L"Своё отсечение (см)",L"自訂近裁剪（公分）"}
    }};
    return translations[index][static_cast<size_t>(lang-1)];
}
struct Values {
    std::array<int,count> numbers{};
    Values(){for(size_t i=0;i<fields.size();++i)numbers[i]=fields[i].initial;}
    int& operator[](Control key){return numbers[static_cast<size_t>(key)];}
    int operator[](Control key)const{return numbers[static_cast<size_t>(key)];}
    bool operator==(const Values&)const=default;
};
inline Values bounded(Values v){for(size_t i=0;i<fields.size();++i)v.numbers[i]=std::clamp(v.numbers[i],fields[i].minimum,fields[i].maximum);return v;}
inline int projection_near_clip(const Values& v,int formal){
    if(!v[enabled]||v[near_clip_mode]==0)return formal;
    return v[near_clip_mode]==1?0:v[near_clip_tenths];
}
struct Cut {
    std::array<int,7> extents{100,100,100,100,100,100,100};int sides{3},isolation{};
    bool operator==(const Cut&)const=default;
};
inline Cut cut(const Values& v){return {{v[unknown],v[bangs],v[side],v[back],v[tail],v[decoration],v[head]},v[cap_sides],v[isolate]};}
inline unsigned hidden_parts(const Cut& cut){
    using State=wuwa_native_mask::State;
    if(cut.isolation)return (cut.isolation!=6?State::head:0U)|((cut.isolation<1||cut.isolation>5)?State::hair:0U);
    unsigned parts{};
    if(cut.extents[0]>=100&&cut.extents[6]>=100)parts|=State::head;
    if(std::all_of(cut.extents.begin(),cut.extents.begin()+6,[](int extent){return extent>=100;}))parts|=State::hair;
    if(parts==(State::head|State::hair))parts|=State::complete;
    return parts;
}
struct Telemetry {
    std::string asset,profile,reason,render_error;uint64_t tick{},actor{},mesh{},generation{},config_revision{},replays{},caps{};
    std::array<float,3> requested{},final{},control{},angles{};
    std::array<uint32_t,9> regions{};bool first_person{},custom{},fallback{},classified{},mask_complete{},head_confirmed{},hair_confirmed{};
    int projection_near_clip_tenths{-1};
};
inline bool export_snapshot(const std::filesystem::path& path,const std::string& asset,const Values& values);
class Store {
    mutable std::mutex mutex_;std::map<std::string,Values> profiles_;std::string scope_;std::filesystem::path path_;
    std::set<std::string> dirty_;
    Values before_;bool comparing_{},editing_global_{};std::atomic<uint64_t> revision_{1};
    std::string editing_scope()const{return editing_global_?"Global":scope_;}
    static std::wstring section(const std::string& asset){return std::wstring(asset.begin(),asset.end());}
    Values read(const std::string& asset)const{
        Values v;if(path_.empty())return v;const auto group=section(asset);
        for(size_t i=0;i<fields.size();++i)v.numbers[i]=static_cast<int>(GetPrivateProfileIntW(group.c_str(),fields[i].key,v.numbers[i],path_.c_str()));
        v=bounded(v);v[enabled]=0;return v;
    }
public:
    void initialize(const std::filesystem::path& directory){std::scoped_lock lock(mutex_);path_=directory/L"WuWaCamera.developer.ini";profiles_.clear();dirty_.clear();scope_.clear();comparing_=editing_global_=false;profiles_.emplace("Global",read("Global"));++revision_;}
    void scope(const std::string& asset){
        std::scoped_lock lock(mutex_);if(scope_==asset)return;
        if(asset.empty()){scope_.clear();comparing_=false;++revision_;wuwa_native_mask::state.clear_applied();return;}
        auto it=profiles_.find(asset);if(it==profiles_.end())it=profiles_.emplace(asset,read(asset)).first;
        scope_=asset;before_=profiles_.at(editing_scope());comparing_=false;++revision_;wuwa_native_mask::state.clear_applied();
    }
    std::string scope()const{std::scoped_lock lock(mutex_);return scope_;}
    bool editing_global()const{std::scoped_lock lock(mutex_);return editing_global_;}
    void edit_global(bool value){std::scoped_lock lock(mutex_);if(editing_global_==value)return;editing_global_=value;const auto it=profiles_.find(editing_scope());before_=it==profiles_.end()?Values{}:it->second;++revision_;}
    Values get()const{std::scoped_lock lock(mutex_);const auto it=profiles_.find(editing_scope());return it==profiles_.end()?Values{}:it->second;}
    Values active()const{
        std::scoped_lock lock(mutex_);if(comparing_)return {};
        const auto role=profiles_.find(scope_);if(role!=profiles_.end()&&role->second[enabled])return role->second;
        const auto global=profiles_.find("Global");return global==profiles_.end()?Values{}:global->second;
    }
    void set(Values value){std::scoped_lock lock(mutex_);const auto asset=editing_scope();if(asset.empty())return;value=bounded(value);if(profiles_[asset]==value)return;profiles_[asset]=value;dirty_.insert(asset);++revision_;wuwa_native_mask::state.clear_applied();}
    void checkpoint(){std::scoped_lock lock(mutex_);const auto it=profiles_.find(editing_scope());before_=it==profiles_.end()?Values{}:it->second;}
    void undo(){Values value;{std::scoped_lock lock(mutex_);value=before_;}set(value);}
    void compare(){std::scoped_lock lock(mutex_);comparing_=!comparing_;++revision_;wuwa_native_mask::state.clear_applied();}
    bool comparing()const{std::scoped_lock lock(mutex_);return comparing_;}
    uint64_t revision()const{return revision_.load();}
    bool save(bool exported=false)const{
        std::string asset;Values value;std::filesystem::path path;
        {std::scoped_lock lock(mutex_);asset=editing_scope();const auto it=profiles_.find(asset);if(path_.empty()||it==profiles_.end())return false;value=it->second;path=exported?path_.parent_path()/L"WuWaCamera-Developer-Parameters.ini":path_;}
        const auto group=section(asset);for(size_t i=0;i<fields.size();++i)
            if(!WritePrivateProfileStringW(group.c_str(),fields[i].key,std::to_wstring(value.numbers[i]).c_str(),path.c_str()))return false;
        return !exported||export_snapshot(path.parent_path()/L"WuWaCamera-Developer-Snapshot.json",asset,value);
    }
    bool save_modified(){
        std::map<std::string,Values> pending;std::filesystem::path path;
        {std::scoped_lock lock(mutex_);path=path_;for(const auto& asset:dirty_)pending.emplace(asset,profiles_.at(asset));}
        if(pending.empty())return true;if(path.empty())return false;
        for(const auto& [asset,value]:pending){const auto group=section(asset);
            for(size_t i=0;i<fields.size();++i)if(!WritePrivateProfileStringW(group.c_str(),fields[i].key,std::to_wstring(value.numbers[i]).c_str(),path.c_str()))return false;
            std::scoped_lock lock(mutex_);if(profiles_.at(asset)==value)dirty_.erase(asset);
        }
        return true;
    }
};
inline Store store;
inline std::atomic<int> action_result{};
inline std::mutex telemetry_mutex;
inline Telemetry telemetry;
inline void publish(Telemetry value){std::scoped_lock lock(telemetry_mutex);
    if(value.asset==telemetry.asset&&value.generation==telemetry.generation){value.profile=telemetry.profile;value.regions=telemetry.regions;value.classified=telemetry.classified;value.mask_complete=telemetry.mask_complete;value.head_confirmed=telemetry.head_confirmed;value.hair_confirmed=telemetry.hair_confirmed;value.replays=telemetry.replays;value.caps=telemetry.caps;value.render_error=telemetry.render_error;}
    telemetry=std::move(value);
}
inline Telemetry snapshot(){std::scoped_lock lock(telemetry_mutex);return telemetry;}
inline uint64_t telemetry_tick(){std::scoped_lock lock(telemetry_mutex);return telemetry.tick;}
inline void render_status(const std::string& label,const std::array<uint32_t,9>& regions,bool classified,bool complete,uint64_t replays,uint64_t caps,bool head_confirmed,bool hair_confirmed){
    std::scoped_lock lock(telemetry_mutex);telemetry.profile=label;telemetry.regions=regions;telemetry.classified=classified;telemetry.mask_complete=complete;telemetry.head_confirmed=head_confirmed;telemetry.hair_confirmed=hair_confirmed;telemetry.replays=replays;telemetry.caps=caps;telemetry.render_error.clear();
}
inline void render_failure(const std::string& reason){std::scoped_lock lock(telemetry_mutex);telemetry.render_error=reason;telemetry.mask_complete=false;}
inline void json_string(std::ostream& out,const std::string& value){
    constexpr char hex[]="0123456789abcdef";out<<'"';for(const unsigned char c:value){if(c=='"'||c=='\\')out<<'\\'<<static_cast<char>(c);else if(c<32)out<<"\\u00"<<hex[c>>4]<<hex[c&15];else out<<static_cast<char>(c);}out<<'"';
}
inline bool export_snapshot(const std::filesystem::path& path,const std::string& asset,const Values& values){
    const auto state=snapshot();std::ofstream out(path,std::ios::binary);out.imbue(std::locale::classic());out<<"{\"schema\":1,\"tick\":"<<GetTickCount64()<<",\"profile\":";json_string(out,asset);
    out<<",\"render_profile\":";json_string(out,state.profile);out<<",\"actor\":"<<state.actor<<",\"mesh\":"<<state.mesh<<",\"generation\":"<<state.generation<<",\"config_revision\":"<<store.revision()<<",\"comparison\":"<<(store.comparing()?"true":"false")<<",\"classified\":"<<(state.classified?"true":"false")<<",\"mask_complete\":"<<(state.mask_complete?"true":"false");
    const auto vector=[&](const char* name,const auto& data){out<<",\""<<name<<"\":[";bool comma=false;for(const auto value:data){if(comma)out<<',';comma=true;out<<value;}out<<']';};
    vector("requested",state.requested);vector("final",state.final);vector("angles",state.angles);vector("regions",state.regions);
    out<<",\"head_confirmed\":"<<(state.head_confirmed?"true":"false")<<",\"hair_confirmed\":"<<(state.hair_confirmed?"true":"false")<<",\"projection_near_clip_tenths_cm\":"<<state.projection_near_clip_tenths;
    out<<",\"render_error\":";json_string(out,state.render_error);out<<",\"camera_reason\":";json_string(out,state.reason);out<<",\"values\":{";
    for(size_t i=0;i<fields.size();++i){if(i)out<<',';std::string name;for(const auto* p=fields[i].key;*p;++p)name.push_back(static_cast<char>(*p));json_string(out,name);out<<':'<<values.numbers[i];}out<<"}}\n";out.close();return bool(out);
}
}
#endif
