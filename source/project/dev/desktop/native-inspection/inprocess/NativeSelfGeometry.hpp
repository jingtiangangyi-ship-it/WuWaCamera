#pragma once
#include "SelfClearance.hpp"
#include "NativeBoneNames.hpp"
#include "BonePoseCapture.hpp"
#include "AnimatedEyeAnchor.hpp"
#include "HeadRotation.hpp"

namespace wuwa_self_geometry {
struct Link {int32_t a{},b{};float radius{};const char* label{};};
class Selection {
    std::array<int32_t,64> points_{};
    std::array<wuwa_bone_names::Info,64> identities_{};
    size_t point_count_{},core_points_{},link_count_{};
    std::array<Link,48> links_{};
    bool valid_{},truncated_{},extended_neck_{};
    int32_t point(const wuwa_bone_names::Snapshot& names,int32_t index){
        for(size_t i=0;i<point_count_;++i)if(points_[i]==index)return static_cast<int32_t>(i);
        if(point_count_>=points_.size()||index<0||static_cast<size_t>(index)>=names.bones.size())return -1;
        const auto i=point_count_++;points_[i]=index;identities_[i]=names.bones[static_cast<size_t>(index)].info;return static_cast<int32_t>(i);
    }
    bool link(const wuwa_bone_names::Snapshot& names,int32_t a,int32_t b,float radius,const char* label){
        if(link_count_>=links_.size())return false;
        const auto x=point(names,a),y=point(names,b);if(x<0||y<0)return false;
        links_[link_count_++]={x,y,radius,label};return true;
    }
public:
    uint64_t samples{},failures{},partial_frames{};
    const char* reason{"NOT_SELECTED"};
    void reset(){valid_=truncated_=false;point_count_=link_count_=0;}
    bool select(const wuwa_bone_names::Snapshot& names,bool extended_neck=false){
        reset();reason="SELF_REQUIRED_NAMED_CHAIN_MISSING";
        extended_neck_=extended_neck;
        if(!names.names_verified||!names.head_name_unique||names.head<0||names.neck<0||
           static_cast<size_t>(names.head)>=names.bones.size()||static_cast<size_t>(names.neck)>=names.bones.size()||
           !wuwa_bone_names::is_head(names.bones[static_cast<size_t>(names.head)].text)||
           !wuwa_bone_names::is_neck(names.bones[static_cast<size_t>(names.neck)].text)){
            reason="SELF_HEAD_NECK_IDENTITY_INVALID";return false;
        }
        constexpr std::array<const char*,11> labels{"bip001spine2","bip001neck","bip001head",
            "bip001lclavicle","bip001lupperarm","bip001lforearm","bip001lhand",
            "bip001rclavicle","bip001rupperarm","bip001rforearm","bip001rhand"};
        std::array<int32_t,11> found{};found.fill(-1);
        // Reuse the resolved head/neck contract instead of imposing a second naming rule.
        found[1]=names.neck;found[2]=names.head;
        for(size_t i=0;i<names.bones.size();++i)for(size_t j=0;j<labels.size();++j)
            if(j!=1&&j!=2&&wuwa_bone_names::canonical(names.bones[i].text)==labels[j]){
                if(found[j]>=0){reason="SELF_BONE_NAME_AMBIGUOUS";return false;}found[j]=static_cast<int32_t>(i);}
        if(found[0]<0)return false;
        constexpr std::array<int,11> parents{-1,0,1,0,3,4,5,0,7,8,9};
        for(size_t i=1;i<found.size();++i)if(found[i]<0||found[static_cast<size_t>(parents[i])]<0||
            names.bones[static_cast<size_t>(found[i])].info.parent!=found[static_cast<size_t>(parents[i])]){
            if(i>=3){found[i]=-1;continue;}
            if(extended_neck_&&i==1){
                auto parent=names.bones[static_cast<size_t>(found[i])].info.parent;
                unsigned steps{};while(parent>=0&&steps++<3&&wuwa_bone_names::is_neck(names.bones[static_cast<size_t>(parent)].text))parent=names.bones[static_cast<size_t>(parent)].info.parent;
                if(parent==found[0])continue;
            }
            reason="SELF_REQUIRED_NAMED_CHAIN_TOPOLOGY_MISMATCH";return false;
        }
        if(!link(names,found[2],found[2],9,"HEAD")||!link(names,found[0],found[1],8,"NECK_CHEST"))return false;
        core_points_=point_count_;
        for(int side:{3,7}){
            if(found[static_cast<size_t>(side+3)]<0)continue;
            if(!link(names,found[static_cast<size_t>(side)],found[static_cast<size_t>(side+1)],9,"SHOULDER")||
               !link(names,found[static_cast<size_t>(side+1)],found[static_cast<size_t>(side+2)],8,"UPPER_ARM")||
               !link(names,found[static_cast<size_t>(side+2)],found[static_cast<size_t>(side+3)],7,"FOREARM")||
               !link(names,found[static_cast<size_t>(side+3)],found[static_cast<size_t>(side+3)],5,"HAND"))return false;
        }
        std::vector<int32_t> hair_roots;
        for(size_t i=0;i<names.bones.size();++i){
            const auto& bone=names.bones[i];
            if(bone.info.parent!=names.head||wuwa_bone_names::canonical(bone.text).find("hair")==std::string::npos)continue;
            hair_roots.push_back(static_cast<int32_t>(i));
            if(!link(names,names.head,static_cast<int32_t>(i),4,"HAIR"))truncated_=true;
        }
        // Cover every proximal root before spending the remaining budget on distal hair.
        for(const auto root:hair_roots){
            for(size_t j=static_cast<size_t>(root)+1;j<names.bones.size();++j)if(names.bones[j].info.parent==root&&
                wuwa_bone_names::canonical(names.bones[j].text).find("hair")!=std::string::npos){
                if(!link(names,root,static_cast<int32_t>(j),4,"HAIR"))truncated_=true;
                break;
            }
        }
        valid_=true;reason="NAMED_CAPSULE_APPROXIMATION_NOT_RENDER_MESH";return true;
    }
    wuwa_self::Geometry read(const wuwa_anchor::Snapshot& actor,uintptr_t mesh,uintptr_t asset,
        const wuwa_bone_names::Array& pose_array,const wuwa_bone_names::Array& reference,
        const wuwa_eye::Transform& mesh_pose,wuwa_anchor::Reader reader,float pose_limit=600.0f,float head_radius=0.0f){
        wuwa_self::Geometry out;out.actor=actor.pawn;out.mesh=mesh;out.asset=asset;out.hair_truncated=truncated_;
        if(!valid_){++failures;return out;}
        std::array<wuwa_bone_capture::RawPose,64> raw{};
        std::array<wuwa_self::Vec,64> world{};
        // Copy contiguous native arrays once per pass. Selected values and links
        // are still compared twice; a partial mapping keeps the sparse reader.
        std::array<wuwa_bone_capture::RawPose,512> first_pose{},second_pose{};
        std::array<wuwa_bone_names::Info,512> infos{};
        std::array<bool,64> omitted{};
        const bool bulk=reader==&wuwa_anchor::copy&&pose_array.count>0&&pose_array.count<=512&&
            reference.count==pose_array.count&&
            wuwa_anchor::copy_range(pose_array.data,first_pose.data(),static_cast<size_t>(pose_array.count)*48)&&
            wuwa_anchor::copy_range(reference.data,infos.data(),static_cast<size_t>(reference.count)*16);
        for(size_t i=0;i<point_count_;++i){
            wuwa_bone_names::Info info{};
            const auto index=static_cast<size_t>(points_[i]);
            if(index>=static_cast<size_t>(pose_array.count)){reason="SELF_POSE_INDEX_OUT_OF_BOUNDS";++failures;return out;}
            if(bulk){info=infos[index];raw[i]=first_pose[index];}
            if((!bulk&&(!wuwa_bone_names::bytes(reader,reference.data+index*16,&info,sizeof(info))||
               !wuwa_bone_capture::read_pose(pose_array.data+index*48,raw[i],reader)))||
               std::memcmp(&info,&identities_[i],sizeof(info))!=0){
                reason="SELF_POSE_OR_REFERENCE_READ_FAILED";++failures;return out;}
            float values[12]{};std::memcpy(values,raw[i].bytes.data(),sizeof(values));
            wuwa_self::Vec local{values[4],values[5],values[6]};
            world[i]=wuwa_eye::apply(mesh_pose,local);
            if(!wuwa_collision::finite(local)||!wuwa_collision::finite(world[i])||wuwa_collision::distance(world[i],actor.pivot)>pose_limit){
                if(i>=core_points_){omitted[i]=true;continue;}
                reason="SELF_POSE_OUT_OF_BOUNDS";++failures;return out;}
        }
        const bool second_bulk=bulk&&wuwa_anchor::copy_range(pose_array.data,second_pose.data(),static_cast<size_t>(pose_array.count)*48);
        for(size_t i=0;i<point_count_;++i){wuwa_bone_capture::RawPose again;
            if(omitted[i])continue;
            if(second_bulk)again=second_pose[static_cast<size_t>(points_[i])];
            if((!second_bulk&&!wuwa_bone_capture::read_pose(pose_array.data+static_cast<size_t>(points_[i])*48,again,reader))||again.bytes!=raw[i].bytes){
                if(i>=core_points_){omitted[i]=true;continue;}
                reason="SELF_POSE_CHANGED_DURING_READ";++failures;return out;}}
        const float scale=std::max({mesh_pose.scale[0],mesh_pose.scale[1],mesh_pose.scale[2]});
        if(scale<(extended_neck_?0.05f:0.5f)||scale>2){reason="SELF_SCALE_PROFILE_UNSUPPORTED";++failures;return out;}
        if(head_radius>0)out.head_radius_limit=head_radius*scale;
        for(size_t i=0;i<link_count_;++i){const auto& l=links_[i];
            if(omitted[static_cast<size_t>(l.a)]||omitted[static_cast<size_t>(l.b)])continue;
            const float radius=i==0&&head_radius>0?out.head_radius_limit:l.radius*scale;
            out.parts[out.count++]={world[static_cast<size_t>(l.a)],world[static_cast<size_t>(l.b)],radius,l.label};
            if(std::strcmp(l.label,"NECK_CHEST")==0){
                wuwa_eye::Transform pose;
                std::memcpy(pose.rotation.data(),raw[static_cast<size_t>(l.a)].bytes.data(),sizeof(pose.rotation));
                if(wuwa_eye::valid(pose)){
                    out.chest_rotation=wuwa_head_rotation::multiply(mesh_pose.rotation,pose.rotation);
                    pose.rotation=out.chest_rotation;out.chest_rotation_valid=wuwa_eye::valid(pose);
                }
            }
            out.hair_parts+=std::strcmp(l.label,"HAIR")==0;
        }
        // An unstable wrist or hair link must not invalidate the current head,
        // neck and torso. Never reuse the previous pose or changed identities.
        partial_frames+=out.count!=link_count_||out.count-out.hair_parts<10;
        out.valid=true;++samples;reason="NAMED_CAPSULE_APPROXIMATION_NOT_RENDER_MESH";return out;
    }
};
}
