#pragma once
#include "NativeBoneNames.hpp"
#include "BonePoseCapture.hpp"
#include "ParentHeadAnchor.hpp"
#include "NativeHeadMaskState.hpp"
#include "NativeEyeCalibration.hpp"
#include "NativeFormMesh.hpp"
#include "AnimationSampleClock.hpp"
#include "CharacterViewPolicy.hpp"
#include "AutoSkinStatus.hpp"
#include "FirstPersonSettings.hpp"
#ifdef WUWA_ACTION_POSE_TRACE
#include "FirstPersonActionTrace.hpp"
#endif
#ifdef WUWA_SELF_CLEARANCE
#include "NativeSelfGeometry.hpp"
#endif

namespace wuwa_animated_head {
inline constexpr size_t pose_array_base_offset=0x630;
inline constexpr size_t pose_array_stride=0x10;
inline constexpr size_t pose_read_index_offset=0x6c4;
inline size_t active_pose_array_offset(uintptr_t mesh,wuwa_anchor::Reader reader,int32_t* read_index_out=nullptr){
    const auto base_offset=wuwa_client::update40()?0x678:pose_array_base_offset;
    int32_t read_index{};
    if(wuwa_anchor::field(reader,mesh,wuwa_client::update40()?0x70c:pose_read_index_offset,read_index)&&(read_index==0||read_index==1)){
        if(read_index_out)*read_index_out=read_index;
        return base_offset+static_cast<size_t>(read_index)*pose_array_stride;
    }
    if(read_index_out)*read_index_out=-1;
    return base_offset;
}
inline bool transform(const wuwa_bone_capture::RawPose& raw,wuwa_eye::Transform& out) {
    float values[12]{};std::memcpy(values,raw.bytes.data(),sizeof(values));
    std::copy_n(values,4,out.rotation.begin());std::copy_n(values+4,3,out.translation.begin());
    std::copy_n(values+8,3,out.scale.begin());return wuwa_eye::valid(out);
}
class Source {
    wuwa_anchor::Reader reader_;
    uintptr_t pawn_{},root_{},mesh_{},asset_{};
    wuwa_bone_names::Snapshot names_;
    wuwa_parent_head::Anchor parent_;
    bool calibrated_{},filtered_{};
    const wuwa_native_eye::Profile* native_eye_profile_{};
    std::string asset_label_;
    bool native_eye_active_{};
    bool model_eye_selected_{};
    uint64_t last_tick_{};
    uint64_t last_masked_tick_{},swap_grace_until_{};
    wuwa_animation_clock::Reading (*sample_clock_)()=wuwa_animation_clock::read;
    wuwa_animation_clock::Reading last_clock_{};
    wuwa_eye::Vec raw_world_{},center_world_{};
    wuwa_eye::Vec mecha_root_{},flight_offset_{};
    bool flight_ready_{};
    float flight_peak_cm_{},flight_step_peak_cm_{};
    uint64_t mecha_root_tick_{};
    uint64_t precise_steps_{},coarse_same_tick_steps_{},clock_fallbacks_{};
    double last_delta_ms_{};float last_filter_alpha_{1};
    wuwa_eye::Vec filtered_component_{};
    wuwa_head_rotation::Quat mesh_rotation_{0,0,0,1};
    wuwa_character_view::Axis view_axis_;
    std::array<int32_t,8> view_indices_{-1,-1,-1,-1,-1,-1,-1,-1};
    wuwa_character_view::View character_view_;
    const char* view_reason_{"DISABLED"};
    const char* view_method_{"NONE"};
    const char* last_view_failure_{"NONE"};
    uintptr_t last_view_failure_asset_{};
    std::array<int32_t,8> last_view_failure_indices_{-1,-1,-1,-1,-1,-1,-1,-1};
    wuwa_eye::Transform last_failed_mesh_{},last_failed_head_{};
    std::array<wuwa_eye::Vec,5> last_failed_body_{};
    uint64_t view_samples_{},view_failures_{},face_calibrations_{},body_calibrations_{};
    uint64_t view_generation_{};
    const char* last_head_failure_{"NONE"};
#ifdef WUWA_SELF_CLEARANCE
    wuwa_self_geometry::Selection self_selection_;
    wuwa_self::Geometry self_geometry_;
    const char* last_self_failure_{"NONE"};
    size_t self_peak_capsules_{},self_peak_hair_{};
    bool self_hair_truncated_seen_{};
#endif
    bool fail(const char* why) { reset();reason=last_head_failure_=why;++failures;return false; }
public:
    uint64_t samples{},failures{},calibrations{},metadata_reads{},pose_buffer_slot1_reads{};
    const char* reason{"NOT_READ"};
    const char* name_reason{"NOT_READ"};
    wuwa_eye::Vec last_world{};
    explicit Source(wuwa_anchor::Reader reader=&wuwa_anchor::copy,wuwa_animation_clock::Reading (*clock)()=wuwa_animation_clock::read):reader_(reader),sample_clock_(clock){}
    const wuwa_character_view::View& character_view()const{return character_view_;}
    uintptr_t mesh_identity()const{return mesh_;}
    uintptr_t asset_identity()const{return asset_;}
    const char* model_name()const{return native_eye_profile_?native_eye_profile_->asset.data():"UNKNOWN";}
    bool native_eye_active()const{return native_eye_active_;}
    bool model_eye_selected()const{return model_eye_selected_;}
    bool had_recent_mask(uint64_t now)const{
        return native_eye_active_||(last_masked_tick_&&now>=last_masked_tick_&&now-last_masked_tick_<=500)||
               (swap_grace_until_&&now<=swap_grace_until_);
    }
    void arm_swap_grace(uint64_t until){swap_grace_until_=until;}
    bool framing_masked()const{
        // Framing already excludes HEAD/HAIR colliders. Keep its body-only offset
        // on the selected calibrated eye while skin/swap draw confirmation renews.
        if(native_eye_active_)return true;
        if(wuwa_auto_skin::active_family(wuwa_native_eye::family(asset_label_)))return model_eye_selected_;
        return model_eye_selected_&&last_tick_&&last_tick_<=swap_grace_until_;
    }
    bool has_native_eye_profile()const{return native_eye_profile_!=nullptr;}
    bool current_mask_active(uint64_t now)const{return wuwa_native_mask::state.active(pawn_,mesh_,asset_,now);}
    const std::string& asset_label()const{return asset_label_;}
    bool fade_ready(uint64_t now)const{
        return asset_label_==wuwa_form_mesh::suizhe_asset||native_eye_active_||
            (!model_eye_selected_&&wuwa_native_mask::state.active(pawn_,mesh_,asset_,now));
    }
    const wuwa_eye::Vec& raw_world()const{return raw_world_;}
    const wuwa_eye::Vec& center_world()const{return center_world_;}
    wuwa_animation_clock::Reading clock_sample()const{return last_clock_;}
    double sample_delta_ms()const{return last_delta_ms_;}
    float filter_alpha()const{return last_filter_alpha_;}
    const wuwa_head_rotation::Quat& mesh_rotation()const{return mesh_rotation_;}
    uint64_t view_generation()const{return view_generation_;}
#ifdef WUWA_ACTION_POSE_TRACE
    wuwa_action_trace::Pose diagnostic_pose(const wuwa_anchor::Snapshot& actor)const{
        wuwa_action_trace::Pose out;
        if(actor.pawn!=pawn_||actor.root!=root_||!calibrated_)return out;
        int32_t read_index_before{};
        const size_t pose_offset=active_pose_array_offset(mesh_,reader_,&read_index_before);
        wuwa_bone_names::Array before{},after{};
        if(!wuwa_anchor::field(reader_,mesh_,pose_offset,before)||before.count!=names_.array.count)return out;
        std::array<int32_t,4> indices{-1,-1,names_.neck,names_.head};
        for(size_t slot=0;slot<2;++slot){
            const char* label=slot==0?"bip001pelvis":"bip001spine2";unsigned matches{};
            for(size_t i=0;i<names_.bones.size();++i)if(wuwa_bone_names::canonical(names_.bones[i].text)==label){indices[slot]=static_cast<int32_t>(i);++matches;}
            if(matches!=1)indices[slot]=-1;
        }
        std::array<uintptr_t,6> addresses{root_+0x1e0,mesh_+0x1e0};
        for(size_t i=0;i<indices.size();++i)if(indices[i]>=0)addresses[i+2]=before.data+static_cast<size_t>(indices[i])*48;
        std::array<wuwa_bone_capture::RawPose,6> raw{};
        for(size_t i=0;i<addresses.size();++i)if(addresses[i])out.valid[i]=wuwa_bone_capture::read_pose(addresses[i],raw[i],reader_)&&transform(raw[i],out.transforms[i]);
        int32_t read_index_after{};
        const size_t pose_offset_after=active_pose_array_offset(mesh_,reader_,&read_index_after);
        out.coherent=pose_offset_after==pose_offset&&read_index_after==read_index_before&&wuwa_anchor::field(reader_,mesh_,pose_offset,after)&&std::memcmp(&before,&after,sizeof(before))==0&&matches(actor);
        for(size_t i=0;i<addresses.size();++i)if(out.valid[i]){
            wuwa_bone_capture::RawPose again;
            if(!wuwa_bone_capture::read_pose(addresses[i],again,reader_)||again.bytes!=raw[i].bytes)out.coherent=false;
        }
        // A rejected diagnostic snapshot never changes Source state or the camera result.
        if(!out.coherent)out.valid.fill(false);
        return out;
    }
    std::optional<wuwa_eye::Vec> diagnostic_calibrated_eye(const wuwa_action_trace::Pose& pose)const{
        if(!native_eye_profile_||!pose.valid[1]||!pose.valid[4])return std::nullopt;
        return wuwa_eye::apply(pose.transforms[1],wuwa_eye::apply(pose.transforms[4],native_eye_profile_->eye_in_neck));
    }
    std::vector<wuwa_bone_capture::RawPose> diagnostic_skin_pose(const wuwa_anchor::Snapshot& actor,
                                                               const wuwa_action_trace::Pose& anchors)const{
        if(!anchors.coherent||!anchors.valid[1]||!anchors.valid[5])return {};
        int32_t read_index_before{},read_index_after{};
        const size_t pose_offset=active_pose_array_offset(mesh_,reader_,&read_index_before);
        wuwa_bone_capture::Frame first,second;
        if(!wuwa_bone_capture::capture(mesh_,pose_offset,first,reader_)||!first.complete||
           first.count!=names_.array.count||!wuwa_bone_capture::capture(mesh_,pose_offset,second,reader_)||
           active_pose_array_offset(mesh_,reader_,&read_index_after)!=pose_offset||read_index_after!=read_index_before||
           !second.complete||first.data!=second.data||first.count!=second.count||
           first.mesh_pose.bytes!=second.mesh_pose.bytes||!matches(actor))return {};
        for(size_t i=0;i<first.bones.size();++i)if(first.bones[i].bytes!=second.bones[i].bytes)return {};
        wuwa_eye::Transform mesh,head;
        if(!transform(first.mesh_pose,mesh)||!transform(first.bones[names_.head],head))return {};
        const auto same=[](const auto& a,const auto& b){return a.rotation==b.rotation&&a.translation==b.translation&&a.scale==b.scale;};
        if(!same(mesh,anchors.transforms[1])||!same(head,anchors.transforms[5]))return {};
        return std::move(first.bones);
    }
#endif
    void recalibrate_view(){++view_generation_;view_axis_.reset();view_method_="WAITING_FOR_UPRIGHT_RECALIBRATION";}
    void reset_position_filter(){filtered_=false;}
#ifdef WUWA_SELF_CLEARANCE
    const wuwa_self::Geometry& geometry()const{return self_geometry_;}
#endif
    void reset() {
        ++view_generation_;
        pawn_=root_=mesh_=asset_=0;names_={};parent_.reset();calibrated_=filtered_=false;last_tick_=0;
        last_masked_tick_=swap_grace_until_=0;
        native_eye_profile_=nullptr;native_eye_active_=model_eye_selected_=false;asset_label_.clear();
        flight_ready_=false;mecha_root_tick_=0;last_clock_={};raw_world_=center_world_={};last_delta_ms_=0;last_filter_alpha_=1;
        mesh_rotation_={0,0,0,1};
        view_axis_.reset();view_indices_.fill(-1);character_view_={};view_reason_="WAITING_FOR_SAMPLE";view_method_="NONE";
#ifdef WUWA_SELF_CLEARANCE
        self_selection_.reset();self_geometry_={};
#endif
    }
    bool matches(const wuwa_anchor::Snapshot& actor)const {
        uintptr_t mesh{},asset{},type{};
        mesh=wuwa_form_mesh::state.read(actor,0x140000000ULL,reader_).mesh;
        return calibrated_ && actor.pawn==pawn_ && actor.root==root_ &&
            mesh==mesh_ &&
            wuwa_anchor::field(reader_,mesh,wuwa_bone_names::current_asset_offset(),asset) && asset==asset_ &&
            wuwa_anchor::field(reader_,mesh,0,type) && type==0x140000000ULL+wuwa_client::rva(wuwa_bone_names::observed_mesh_vtable_rva);
    }
    bool sample(const wuwa_anchor::Snapshot& actor,uintptr_t base,uint64_t now,wuwa_eye::Vec& world,bool follow=false,float fallback_yaw=0,bool calibrate_view=true,bool stunt_flight=false) {
        character_view_={};view_reason_=follow?"WAITING_FOR_FACE_CALIBRATION":"DISABLED";
        if(!follow){if(view_axis_.ready())++view_generation_;view_axis_.reset();view_method_="NONE";}
        if(!actor.actor_readable)return fail("HEAD_ACTOR_NOT_READY");
        uintptr_t mesh{},asset{},type{};
        const auto form=wuwa_form_mesh::state.read(actor,base,reader_);
        mesh=form.mesh;
        // A flying stunt animates the whole mech away from its movement root for several frames.
        // Keep regular stale-mesh recovery separate from this intentional movement.
        const bool aerial_mecha=form.mecha&&stunt_flight;
        float pose_limit=aerial_mecha?1500.f:form.suizhe?wuwa_form_mesh::suizhe_pose_limit:600.0f;
        if(!wuwa_anchor::object_pointer(mesh) ||
           !wuwa_anchor::field(reader_,mesh,wuwa_bone_names::current_asset_offset(),asset))return fail("HEAD_MESH_LINK_INVALID");
        if(!wuwa_anchor::field(reader_,mesh,0,type) || type!=base+wuwa_client::rva(wuwa_bone_names::observed_mesh_vtable_rva))
            return fail("HEAD_COMPONENT_TYPE_CHANGED");
        int32_t read_index_before{};
        const size_t pose_offset=active_pose_array_offset(mesh,reader_,&read_index_before);
        wuwa_bone_names::Array before{},after{};
        if(!wuwa_anchor::field(reader_,mesh,pose_offset,before) || !wuwa_anchor::object_pointer(before.data) ||
           before.count<16 || before.count>512 || before.capacity<before.count || before.capacity>4096)
            return fail("HEAD_POSE_ARRAY_INVALID");
        const bool changed=actor.pawn!=pawn_ || actor.root!=root_ || mesh!=mesh_ || asset!=asset_;
        if(changed) {
            const bool had_recent=had_recent_mask(now);
            const uint64_t kept_grace=swap_grace_until_>now?swap_grace_until_:(had_recent?now+250:0);
            reset();++metadata_reads;
            swap_grace_until_=kept_grace;
            names_=wuwa_bone_names::read(mesh,base,before.count,true,reader_);
            name_reason=names_.reason;
            if(!names_.names_verified || !names_.head_name_unique || !names_.head_descends_from_neck)
                return fail("HEAD_NAMED_CHAIN_NOT_VERIFIED");
            if(names_.bones[static_cast<size_t>(names_.head)].info.parent!=names_.neck)
                return fail("HEAD_PARENT_NOT_DIRECT_NECK");
            pawn_=actor.pawn;root_=actor.root;mesh_=mesh;asset_=asset;
            wuwa_bone_names::Name asset_name{};std::string asset_text;
            native_eye_profile_=nullptr;
            if(wuwa_anchor::field(reader_,asset,0x18,asset_name)&&wuwa_bone_names::resolve(base,asset_name,asset_text,reader_)){
                asset_label_=asset_text;
                for(auto& c:asset_label_)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))c='_';
                native_eye_profile_=wuwa_native_eye::find(asset_text,names_);
            }
            const std::array<std::string,8> labels{"facialcheeka01l","facialcheeka01r","facialmoutha01m","bip001lclavicle","bip001rclavicle",
                "bip001spine2","bip001lupperarm","bip001rupperarm"};
            for(size_t slot=0;slot<labels.size();++slot){
                int matches=0;
                for(size_t i=0;i<names_.bones.size();++i){
                    const auto& bone=names_.bones[i];
                    const auto parent=slot<3?names_.head:slot<5?names_.bones[static_cast<size_t>(names_.neck)].info.parent:
                        slot==5?bone.info.parent:view_indices_[slot==6?3:4];
                    if(bone.info.parent==parent&&wuwa_bone_names::canonical(bone.text)==labels[slot]){
                        view_indices_[slot]=static_cast<int32_t>(i);++matches;
                    }
                }
                if(matches!=1)view_indices_[slot]=-1;
            }
#ifdef WUWA_SELF_CLEARANCE
            (void)self_selection_.select(names_,native_eye_profile_&&(native_eye_profile_->asset=="SS1Huli"||native_eye_profile_->asset=="R2T1AimisiGDMd10011"));
#endif
        }
        if(names_.array.count!=before.count)return fail("HEAD_REFERENCE_POSE_COUNT_CHANGED");
        // The reference table is immutable only while both the array head and selected records match.
        wuwa_bone_names::Array reference{};
        if(!wuwa_anchor::field(reader_,asset,wuwa_bone_names::reference_info_offset(),reference) ||
            std::memcmp(&reference,&names_.array,sizeof(reference))!=0)return fail("HEAD_REFERENCE_TABLE_CHANGED");
        for(const auto index:{names_.head,names_.neck}) {
            wuwa_bone_names::Info info{};
            if(!wuwa_bone_names::bytes(reader_,reference.data+static_cast<size_t>(index)*16,&info,sizeof(info)) ||
                std::memcmp(&info,&names_.bones[static_cast<size_t>(index)].info,sizeof(info))!=0)
                return fail("HEAD_REFERENCE_IDENTITY_CHANGED");
        }
        wuwa_bone_capture::RawPose mesh_raw{},mesh_final{},neck_raw{},head_raw{};
        wuwa_eye::Transform mesh_pose,neck_pose,head_pose;
        if(!wuwa_bone_capture::read_pose(mesh+0x1e0,mesh_raw,reader_) || !transform(mesh_raw,mesh_pose) ||
           !wuwa_bone_capture::read_pose(before.data+static_cast<size_t>(names_.neck)*48,neck_raw,reader_) ||
           !transform(neck_raw,neck_pose))return fail("HEAD_TRANSFORM_INVALID");
        wuwa_parent_head::Identity id{asset,names_.head,names_.neck,before.count,true,true};
        // Component-space interpretation was supported by named 120-frame reconstruction;
        // it remains an experimental runtime interpretation, not an engine socket-query comparison.
        if(!calibrated_) {
            if(!wuwa_bone_capture::read_pose(before.data+static_cast<size_t>(names_.head)*48,head_raw,reader_) ||
               !transform(head_raw,head_pose) || !parent_.calibrate(id,neck_pose,head_pose))
                return fail("HEAD_PARENT_CALIBRATION_INVALID");
            wuwa_bone_capture::RawPose neck_again{},head_again{};
            if(!wuwa_bone_capture::read_pose(before.data+static_cast<size_t>(names_.neck)*48,neck_again,reader_) ||
               !wuwa_bone_capture::read_pose(before.data+static_cast<size_t>(names_.head)*48,head_again,reader_) ||
               neck_again.bytes!=neck_raw.bytes || head_again.bytes!=head_raw.bytes)
                return fail("HEAD_CALIBRATION_CHANGED_DURING_READ");
        }
        const auto center=parent_.predict(id,neck_pose);
        auto target=center;
        const auto eye_settings=wuwa_settings::store.active();
        const bool model_eye=native_eye_profile_&&eye_settings.hide_head&&wuwa_native_mask::state.requested();
        native_eye_active_=model_eye&&wuwa_native_mask::state.active(actor.pawn,mesh,asset,now
#ifdef WUWA_DEVELOPER
            ,wuwa_native_mask::State::head
#endif
        );
        if(native_eye_active_)last_masked_tick_=now;
        // Calibration belongs to this model, not to the render acknowledgement's lease.
        if(model_eye_selected_!=model_eye){filtered_=false;model_eye_selected_=model_eye;}
        if(model_eye)target=wuwa_eye::apply(neck_pose,native_eye_profile_->eye_in_neck);
        if(!target||!center)return fail("HEAD_PARENT_PREDICTION_INVALID");
        bool view_ok=false,calibration_read=false,body_read=false,view_waiting=false;
        std::array<wuwa_bone_capture::RawPose,8> landmark_raw{};
        std::array<bool,8> used{};
        std::array<wuwa_eye::Transform,8> landmarks{};
        if(follow){
            view_reason_="HEAD_VIEW_POSE_INVALID";
            view_ok=wuwa_bone_capture::read_pose(before.data+static_cast<size_t>(names_.head)*48,head_raw,reader_)&&transform(head_raw,head_pose);
            if(view_ok&&!view_axis_.ready()&&calibrate_view){
                auto read_landmark=[&](size_t i){
                    if(view_indices_[i]<0)return false;
                    wuwa_bone_names::Info info{};
                    if(!wuwa_bone_names::bytes(reader_,reference.data+static_cast<size_t>(view_indices_[i])*16,&info,sizeof(info))||
                       std::memcmp(&info,&names_.bones[static_cast<size_t>(view_indices_[i])].info,sizeof(info))!=0||
                       !wuwa_bone_capture::read_pose(before.data+static_cast<size_t>(view_indices_[i])*48,landmark_raw[i],reader_)||
                       !transform(landmark_raw[i],landmarks[i]))return false;
                    used[i]=true;return true;
                };
                view_ok=read_landmark(0)&&read_landmark(1)&&read_landmark(2)&&
                    view_axis_.calibrate(head_pose,landmarks[0].translation,landmarks[1].translation,landmarks[2].translation);
                if(view_ok){view_method_="FACE_LANDMARKS";}
                else{
                    used={};view_reason_="HEAD_VIEW_BODY_CALIBRATION_UNAVAILABLE";
                    view_ok=read_landmark(5)&&read_landmark(6)&&read_landmark(7)&&view_indices_[5]==names_.bones[static_cast<size_t>(names_.neck)].info.parent&&
                        view_axis_.calibrate_torso(head_pose,landmarks[5].translation,neck_pose.translation,landmarks[6].translation,landmarks[7].translation);
                    if(view_ok){body_read=true;view_method_="NAMED_TORSO_UPPER_ARMS";}
                    else{
                        used={};view_ok=read_landmark(3)&&read_landmark(4)&&
                            view_axis_.calibrate_body(head_pose,neck_pose.translation,landmarks[3].translation,landmarks[4].translation);
                        if(view_ok){body_read=true;view_method_="NAMED_SHOULDERS_NECK";}
                    }
                }
                calibration_read=view_ok;if(calibration_read)++view_generation_;
            }
            if(view_ok&&!view_axis_.ready()){
                view_ok=false;view_waiting=true;view_reason_="WAITING_FOR_NEUTRAL_REFERENCE";
            }
        }
#ifdef WUWA_SELF_CLEARANCE
        // During a fast maneuver the mesh can still belong to the previous root sample.
        // Rebase only that translation, before constructing both the eye and collision capsules.
        if(form.mecha&&model_eye&&!aerial_mecha){
            const auto eye=wuwa_eye::apply(mesh_pose,*target);
            const auto distance2=[](const auto& a,const auto& b){
                float sum=0;for(size_t i=0;i<3;++i){const float d=a[i]-b[i];sum+=d*d;}return sum;
            };
            if(distance2(eye,actor.pivot)<=pose_limit*pose_limit){
                mecha_root_=actor.pivot;mecha_root_tick_=now;
            }else if(mecha_root_tick_&&now>=mecha_root_tick_&&now-mecha_root_tick_<=100&&
                     distance2(eye,mecha_root_)<300.f*300.f&&distance2(actor.pivot,mecha_root_)<1800.f*1800.f){
                for(size_t i=0;i<3;++i)mesh_pose.translation[i]+=actor.pivot[i]-mecha_root_[i];
                filtered_=false;
            }
        }
        if(aerial_mecha){
            mecha_root_tick_=0;
            // A sustained roll moves the rendered cockpit well outside the
            // movement root. Extend the envelope only along a continuous path
            // on the same identified mesh. Reject teleports and stale samples.
            if(model_eye&&flight_ready_&&now>=last_tick_&&now-last_tick_<=100){
                const auto eye=wuwa_eye::apply(mesh_pose,*target);
                float step2=0;
                for(size_t i=0;i<3;++i){
                    const float d=eye[i]-actor.pivot[i]-flight_offset_[i];
                    step2+=d*d;
                }
                if(std::isfinite(step2))flight_step_peak_cm_=std::max(flight_step_peak_cm_,std::sqrt(step2));
                if(step2<=400.f*400.f)pose_limit=3000.f;
            }
            // The 35 ms local pose filter trails the cockpit during a roll.
            filtered_=false;
        }
        self_geometry_=self_selection_.read(actor,mesh,asset,before,reference,mesh_pose,reader_,pose_limit,
            form.suizhe?wuwa_form_mesh::suizhe_head_radius:0.0f);
        if(!self_geometry_.valid)last_self_failure_=self_selection_.reason;
#ifdef WUWA_DEVELOPER
        self_geometry_.separate_hair_mask=model_eye;
        self_geometry_.hair_masked=model_eye&&wuwa_native_mask::state.active(actor.pawn,mesh,asset,now,wuwa_native_mask::State::hair);
#endif
        self_peak_capsules_=std::max(self_peak_capsules_,self_geometry_.count);
        self_peak_hair_=std::max(self_peak_hair_,self_geometry_.hair_parts);
        self_hair_truncated_seen_=self_hair_truncated_seen_||self_geometry_.hair_truncated;
#endif
        uintptr_t final_mesh{},final_asset{},final_root{};
        int32_t read_index_after{};
        const size_t pose_offset_after=active_pose_array_offset(mesh,reader_,&read_index_after);
        if(pose_offset_after!=pose_offset || read_index_after!=read_index_before ||
           !wuwa_anchor::field(reader_,mesh,pose_offset,after) || std::memcmp(&before,&after,sizeof(before))!=0 ||
           !wuwa_bone_capture::read_pose(mesh+0x1e0,mesh_final,reader_) || mesh_raw.bytes!=mesh_final.bytes ||
           (final_mesh=wuwa_form_mesh::state.read(actor,base,reader_).mesh)!=mesh ||
           !wuwa_anchor::field(reader_,mesh,wuwa_bone_names::current_asset_offset(),final_asset) || final_asset!=asset ||
           !wuwa_anchor::field(reader_,actor.pawn,0x1a0,final_root) || final_root!=actor.root)
            return fail("HEAD_SAMPLE_IDENTITY_OR_HEADER_CHANGED");
        if(follow&&view_ok){
            wuwa_bone_capture::RawPose final_head{};
            view_ok=wuwa_bone_capture::read_pose(before.data+static_cast<size_t>(names_.head)*48,final_head,reader_)&&final_head.bytes==head_raw.bytes;
            if(calibration_read)for(size_t i=0;i<landmark_raw.size();++i)if(used[i]){
                wuwa_bone_capture::RawPose final_landmark{};
                view_ok=view_ok&&wuwa_bone_capture::read_pose(before.data+static_cast<size_t>(view_indices_[i])*48,final_landmark,reader_)&&final_landmark.bytes==landmark_raw[i].bytes;
            }
            if(body_read){wuwa_bone_capture::RawPose final_neck{};
                view_ok=view_ok&&wuwa_bone_capture::read_pose(before.data+static_cast<size_t>(names_.neck)*48,final_neck,reader_)&&final_neck.bytes==neck_raw.bytes;}
            view_reason_="HEAD_VIEW_POSE_CHANGED_DURING_READ";
            if(view_ok){
                character_view_=view_axis_.sample(mesh_pose,head_pose,fallback_yaw);
                float distance2{};for(size_t i=0;i<3;++i){const float d=character_view_.position[i]-actor.pivot[i];distance2+=d*d;}
                character_view_.valid=character_view_.valid&&distance2<=pose_limit*pose_limit;
                view_ok=character_view_.valid;view_reason_=view_ok?"CALIBRATED_HEAD_DIRECTION_LEVEL_HORIZON":"HEAD_VIEW_DIRECTION_INVALID";
                if(view_ok&&calibration_read){if(body_read)++body_calibrations_;else ++face_calibrations_;}
            }
            if(!view_ok&&calibration_read){++view_generation_;view_axis_.reset();view_method_="NONE";}
        }
        if(follow){if(character_view_.valid)++view_samples_;else if(!view_waiting){
            ++view_failures_;last_view_failure_=view_reason_;last_view_failure_asset_=asset;last_view_failure_indices_=view_indices_;
            last_failed_mesh_=mesh_pose;last_failed_head_=head_pose;
            last_failed_body_={neck_pose.translation,landmarks[3].translation,landmarks[4].translation,landmarks[6].translation,landmarks[7].translation};
        }}
        if(!calibrated_){calibrated_=true;++calibrations;}
        if(now<last_tick_)return fail("HEAD_CLOCK_MOVED_BACKWARDS");
        const auto clock=sample_clock_();const auto elapsed=wuwa_animation_clock::elapsed_ms(last_clock_,clock);
        raw_world_=wuwa_eye::apply(mesh_pose,*target);
        center_world_=wuwa_eye::apply(mesh_pose,*center);
        if(!wuwa_eye::finite(center_world_))return fail("HEAD_CENTER_REFERENCE_INVALID");
        last_delta_ms_=elapsed?*elapsed:static_cast<double>(now-last_tick_);last_filter_alpha_=1;
        if(!filtered_ || now-last_tick_>250 || (elapsed&&*elapsed>250))filtered_component_=*target;
        else {
            // Camera freshness still uses uptime; animation integration needs the
            // actual interval even when multiple frames share one uptime tick.
            if(elapsed){++precise_steps_;if(now==last_tick_&&*elapsed>0)++coarse_same_tick_steps_;}else ++clock_fallbacks_;
            const float alpha=-std::expm1(-static_cast<float>(last_delta_ms_)/35.0f);last_filter_alpha_=alpha;
            for(size_t i=0;i<3;++i)filtered_component_[i]+=alpha*((*target)[i]-filtered_component_[i]);
        }
        world=wuwa_eye::apply(mesh_pose,filtered_component_);
        float distance2=0;
        for(size_t i=0;i<3;++i){const auto d=world[i]-actor.pivot[i];distance2+=d*d;}
        if(aerial_mecha&&std::isfinite(distance2))flight_peak_cm_=std::max(flight_peak_cm_,std::sqrt(distance2));
        if(!wuwa_eye::finite(world) || distance2>pose_limit*pose_limit)return fail("HEAD_WORLD_REFERENCE_OUT_OF_BOUNDS");
        flight_ready_=aerial_mecha&&model_eye;
        if(flight_ready_)for(size_t i=0;i<3;++i)flight_offset_[i]=world[i]-actor.pivot[i];
        mesh_rotation_=mesh_pose.rotation;
        filtered_=true;last_tick_=now;last_clock_=clock;last_world=world;++samples;
        if(read_index_before==1)++pose_buffer_slot1_reads;
        reason=model_eye?"MODEL_EYE_SURFACE_CENTER_FROM_NECK_RENDER_ONLY":"NAMED_NECK_RECONSTRUCTED_HEAD_REFERENCE_NOT_CALIBRATED_EYE";return true;
    }
    void report(std::ostream& file)const {
        const auto vector=[&](const auto& value){file<<'[';for(size_t i=0;i<value.size();++i){if(i)file<<',';
            if(std::isfinite(value[i]))file<<value[i];else file<<"null";}file<<']';};
        const auto pose=[&](const wuwa_eye::Transform& value){file<<"{\"rotation\":";vector(value.rotation);
            file<<",\"position\":";vector(value.translation);file<<",\"scale\":";vector(value.scale);file<<'}';};
        file<<"\"model_eye_selected\":"<<(model_eye_selected_?"true":"false")<<",\"mask_confirmed_for_model_eye\":"<<(native_eye_active_?"true":"false")
            <<",\"last_head_failure\":\""<<last_head_failure_<<"\",\"last_failed_view_mesh\":";pose(last_failed_mesh_);
        file<<",\"last_failed_view_head\":";pose(last_failed_head_);
        file<<",\"last_failed_view_body\":[";
        for(size_t i=0;i<last_failed_body_.size();++i){if(i)file<<',';vector(last_failed_body_[i]);}file<<"],";
#ifdef WUWA_SELF_CLEARANCE
        file<<"\"mecha_raw_eye_peak_cm\":"<<flight_peak_cm_<<",\"mecha_eye_step_peak_cm\":"<<flight_step_peak_cm_<<',';
        file<<"\"self_geometry_samples\":"<<self_selection_.samples<<",\"self_geometry_failures\":"<<self_selection_.failures
            <<",\"self_geometry_partial_frames\":"<<self_selection_.partial_frames
            <<",\"self_geometry_last_failure\":\""<<last_self_failure_<<"\""
            <<",\"self_peak_capsules\":"<<self_peak_capsules_<<",\"self_peak_hair_capsules\":"<<self_peak_hair_
            <<",\"self_hair_truncated_seen\":"<<(self_hair_truncated_seen_?"true":"false")
            <<",\"self_geometry_reason\":\""<<self_selection_.reason<<"\",\"self_capsules\":"<<self_geometry_.count
            <<",\"self_hair_capsules\":"<<self_geometry_.hair_parts<<",\"self_hair_truncated\":"<<(self_geometry_.hair_truncated?"true":"false")
            <<",\"self_shape_is_render_mesh\":false,";
#endif
        file<<"\"animated_head_samples\":"<<samples<<",\"animated_head_slot1_reads\":"<<pose_buffer_slot1_reads<<",\"animated_head_failures\":"<<failures
            <<",\"animated_head_precise_steps\":"<<precise_steps_<<",\"animated_head_same_uptime_precise_steps\":"<<coarse_same_tick_steps_
            <<",\"animated_head_clock_fallbacks\":"<<clock_fallbacks_<<",\"animated_head_delta_ms\":"<<last_delta_ms_
            <<",\"animated_head_filter_alpha\":"<<last_filter_alpha_
            <<",\"character_view_samples\":"<<view_samples_<<",\"character_view_failures\":"<<view_failures_
            <<",\"character_view_reason\":\""<<view_reason_<<"\",\"character_view_roll_follow\":false"
            <<",\"character_view_method\":\""<<view_method_<<"\",\"character_view_last_failure\":\""<<last_view_failure_<<'"'
            <<",\"character_view_last_failure_asset\":"<<last_view_failure_asset_
            <<",\"character_view_last_failure_indices\":["<<last_view_failure_indices_[0]<<','<<last_view_failure_indices_[1]<<','
            <<last_view_failure_indices_[2]<<','<<last_view_failure_indices_[3]<<','<<last_view_failure_indices_[4]<<','
            <<last_view_failure_indices_[5]<<','<<last_view_failure_indices_[6]<<','<<last_view_failure_indices_[7]<<']'
            <<",\"character_view_face_calibrations\":"<<face_calibrations_<<",\"character_view_body_calibrations\":"<<body_calibrations_
            <<",\"animated_head_calibrations\":"<<calibrations<<",\"animated_head_metadata_reads\":"<<metadata_reads
            <<",\"animated_head_reason\":\""<<reason<<"\",\"animated_head_index\":"<<names_.head
            <<",\"animated_head_name_reason\":\""<<name_reason<<'"'
            <<",\"animated_neck_index\":"<<names_.neck<<",\"animated_head_world\":["<<last_world[0]<<','
            <<last_world[1]<<','<<last_world[2]<<"],\"eye_calibration_verified\":false,\"head_visibility_modified\":false";
    }
};
}
