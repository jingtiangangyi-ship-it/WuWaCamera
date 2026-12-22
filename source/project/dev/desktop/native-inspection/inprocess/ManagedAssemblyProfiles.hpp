#pragma once
#include <array>
#include <string>
#include <cstring>
namespace wuwa_managed_profiles {
struct Profile{const char* name;std::array<const char*,3> guids;};
inline constexpr std::array<Profile,7> verified{{
    {"CN_PRE_3_7_17",{"922c200e-a354-49f9-b9bb-22311e0e36fc","f2c9e329-0f5e-4676-9aa1-d7c93bbdb1d1","b206537a-e024-4dc9-a119-e03902eeb7c5"}},
    {"CN_3_7_17_20261027",{"398499d1-a649-4e50-8ac2-270d7cbbc858","f2c9e329-0f5e-4676-9aa1-d7c93bbdb1d1","b206537a-e024-4dc9-a119-e03902eeb7c5"}},
    {"CN_3_7_18_20261106",{"630e3143-f5eb-42e7-940c-5f1af45f3fb6","f2c9e329-0f5e-4676-9aa1-d7c93bbdb1d1","b206537a-e024-4dc9-a119-e03902eeb7c5"}},
    {"CN_3_8_20261112",{"793dfd03-0f45-4cd2-8afc-a8fedff89320","aa15259e-a086-4bbf-aec2-b8803dd11d8b","366f81fc-deb9-49b2-9f80-2d070835a99e"}},
    {"CN_3_8_10_20261114",{"7c365930-9ddb-4434-81d0-61403b9ec299","aa15259e-a086-4bbf-aec2-b8803dd11d8b","366f81fc-deb9-49b2-9f80-2d070835a99e"}},
    {"CN_3_8_HOTFIX_20261118",{"8f46bfc5-2324-43f2-ba98-470982097176","c7c1d27f-8666-44e0-8bef-c978808a5361","366f81fc-deb9-49b2-9f80-2d070835a99e"}},
    {"CN_3_8_HOTFIX_20261121",{"e0dfb80a-b54e-4ff9-80fc-cd56289f7fcb","c7c1d27f-8666-44e0-8bef-c978808a5361","366f81fc-deb9-49b2-9f80-2d070835a99e"}}
}};
inline const Profile* match(const std::array<std::string,3>& guids){
    for(const auto& profile:verified){bool same=true;for(size_t i=0;i<guids.size();++i)same=same&&_stricmp(guids[i].c_str(),profile.guids[i])==0;if(same)return &profile;}
    return nullptr;
}
inline bool can_verify_game(const std::array<std::string,3>& guids,bool native_update38){
    if(guids[0].empty())return false;
    if(native_update38){
        for(const auto& guid:guids){
            if(guid.size()!=36)return false;
            for(size_t n=0;n<guid.size();++n){
                const char c=guid[n];const bool separator=n==8||n==13||n==18||n==23;
                if(separator?c!='-':!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return false;
            }
        }
        for(size_t i=0;i<3;++i){
            for(size_t legacy=0;legacy<3;++legacy)if(_stricmp(guids[i].c_str(),verified[legacy].guids[i])==0)return false;
        }
        // This only admits metadata verification, never JIT compilation or a detour.
        return true;
    }
    // A known Game may not borrow another family's core. Unknown Games still need the matching native epoch.
    for(size_t i=0;i<verified.size();++i)
        if(_stricmp(guids[0].c_str(),verified[i].guids[0])==0)return (i>=3)==native_update38&&match(guids)!=nullptr;
    for(size_t i=0;i<verified.size();++i){
        if((i>=3)!=native_update38)continue;
        const auto& family=verified[i];
        if(_stricmp(guids[1].c_str(),family.guids[1])==0&&_stricmp(guids[2].c_str(),family.guids[2])==0)return true;
    }
    return false;
}
}
