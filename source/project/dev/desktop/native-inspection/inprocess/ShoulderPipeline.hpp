#pragma once
#include "GameWindowInput.hpp"
#include "MechaCameraDirector.hpp"
#include "NativeGameplayGuard.hpp"
#include "NativeProjectionPolicy.hpp"
#include "FirstPersonClearance.hpp"
#include "RenderIdentityWitness.hpp"
#include "InteractionView.hpp"
#include "DeveloperCamera.hpp"
#ifdef WUWA_ACTION_IDLE
#include "ActionIdleCamera.hpp"
#endif
#include "NativeFormMesh.hpp"
#ifdef WUWA_BODY_MANAGED_FACING
#include "NativeViewGuard.hpp"
#endif
#ifdef WUWA_SETTINGS_PANEL
#include "FirstPersonNearClip.hpp"
#include "ShoulderZoom.hpp"
#include "FirstPersonSensory.hpp"
#include "ShoulderActionCamera.hpp"
#include "SwimSurface.hpp"
#include "SwimEyeStability.hpp"
#include "GravityViewPolicy.hpp"
#include "ActorHeading.hpp"
#include "NativeTickBodyFollow.hpp"
#include "CameraTransition.hpp"
#include "FullRotationCamera.hpp"
#include "NativeCombatState.hpp"
#include "ClimbViewStability.hpp"
#include "MouseLookResume.hpp"
#include "FirstPersonEyeHeight.hpp"
#include "FirstPersonActionSignals.hpp"
#include "FirstPersonDynamics.hpp"
#ifdef WUWA_WORLD_COLLISION
#include "ShoulderEnvironment.hpp"
#endif
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
#include "NativeAnimatedHead.hpp"
#include "BodyLookPolicy.hpp"
#include "ObserverEyePolicy.hpp"
#include "TorsoEyeAlignment.hpp"
#if defined(WUWA_SETTINGS_PANEL) && defined(WUWA_SELF_CLEARANCE)
#include "ShoulderComposition.hpp"
#endif
#endif
#ifdef WUWA_WORLD_COLLISION
#include "NativeCameraCollision.hpp"
#include "FirstPersonJointClearance.hpp"
#include "NativeActionState.hpp"
#include "WaterView.hpp"
#include "NativeSprintState.hpp"
#include "FollowTrace.hpp"
#include "ShoulderCollisionTrace.hpp"
#include "ViewAnglePolicy.hpp"
#include "IdleMotionTrace.hpp"
#include "GroundBodyFramingTrace.hpp"
#include "GroundBodyFraming.hpp"
#include "GroundBodyRecovery.hpp"
#include "FirstPersonFraming.hpp"
#include "SprintLowering.hpp"
#endif
#include <ostream>

namespace wuwa_side {
struct Cache {
    bool native_shoulder{};
    bool shoulder_swimming{},diving{},water_framed{};
    float dive_pitch{};
    bool shoulder_dynamic{},shoulder_battle{},shoulder_vehicle{};
    float shoulder_requested_distance{},shoulder_requested_fov{};
    std::array<float,3> shoulder_pivot{},shoulder_candidate{};
#ifdef WUWA_SETTINGS_PANEL
    float fov_override{};
    bool cinema_view{};
    int interaction_view{};
    bool transition_rotation{},transition_return{},transition_near_head{},exit_head_mask{};
    int near_clip_tenths{};
    bool first_person_custom{};
    bool full_head_rotation{};
    float action_yaw_offset{};
    bool gliding{};
    bool free_look_active{};
    bool gravity_rotation{};
    bool shoulder_bank_roll{};
    float traversal_roll_limit{};
    bool near_eye_frame()const{
        return !stock_fallback&&((first_person_custom&&!transition_rotation)||transition_near_head);
    }
#endif
    float render_fov{};
    bool stock_fallback{};
    wuwa_native::Pose solved{};
    wuwa_anchor::Snapshot anchor{};
    wuwa_gameplay::State guard{};
    wuwa_native::DesktopSession::Selection selection{};
    uintptr_t player{};
    uint64_t tick{};
    bool valid{};
};
class Pipeline {
#ifdef WUWA_SIDE_FIXTURE
    friend struct ObserverEyeFixture;
#endif
    wuwa_anchor::Reader source_reader_;
    struct Observation {
        uint64_t tick{};
        uintptr_t player{};
        wuwa_anchor::Snapshot anchor;
        wuwa_gameplay::State guard;
    };
    mutable std::mutex mutex;
    wuwa_native::DesktopSession session;
    Cache cache;
#ifdef WUWA_SETTINGS_PANEL
    wuwa_settings::Sway sway,swim_sway;
    wuwa_swim_eye::Filter swim_eye;
    bool previous_gravity{};
    uint64_t gravity_first_frames{},gravity_shoulder_frames{};
    wuwa_tick_body::Controller body_follow;
    wuwa_transition::Blend transition;
    wuwa_combat::Source combat_source;
    wuwa_combat::Policy combat_policy;
    wuwa_mecha::Director mecha_camera_;
    uint64_t mecha_first_frames_{},mecha_shoulder_frames_{},mecha_motion_frames_{};
    int mecha_seen_flags_{},mecha_last_move_{};
    uint64_t mecha_stunt_frames_{},mecha_stunt_locks_{},mecha_drop_tick_{};
    const char* mecha_drop_reason_="NONE";
    uint64_t mecha_blend_frames_{},mecha_aerial_frames_{},mecha_aerial_failures_{};
    float mecha_peak_eye_offset_{};
    wuwa_fp_dynamics::Controller fp_dynamics_;
    wuwa_fp_dynamics::Result fp_dyn_result_{};
    uint64_t last_air_dodge_tick_{};
    struct AirViewStats {
        uint64_t frames{},dodge{},swing{},flying{},glide{},peak_tick{};
        int peak_move{};
        float peak_gap{};
    } air_stats_;
    wuwa_idle_showcase::Director idle_cinema_;
    uint64_t idle_cinema_epoch_{},idle_cinema_generation_{};
    uint64_t combat_stock_frames{};
    bool combat_episode_{};
    int combat_return_mode_{};
    uint64_t combat_choice_at_entry_{},combat_switches_{},combat_manual_changes_{},combat_restores_{};
    bool combat_blending_{};
    uint64_t combat_transition_frames{};
    wuwa_joint::Solver transition_joint;
    uint64_t transition_frames{},transition_rejected{};
    float transition_progress{1};
    wuwa_mouse_resume::Presence cursor_presence;
#ifdef WUWA_ANIMATED_HEAD_PROBE
    wuwa_character_view::Look character_look;
    wuwa_character_view::FaceLook face_look;
    wuwa_head_rotation::Follow full_look;
    wuwa_full_camera::Controller full_camera;
    wuwa_head_rotation::Position head_position;
    wuwa_climb_view::Stability climb_view;
    wuwa_observer_eye::Policy observer_eye;
    wuwa_torso_eye::Policy torso_eye;
    bool previous_head_position{};
    bool previous_position_frame_valid{};
    bool previous_full_head_rotation{};
    bool full_head_calibrated{};
    std::array<uint64_t,6> full_head_identity{};
    float actor_heading_bias{};
    bool actor_heading_ready{};
    float last_actor_yaw{},last_control_yaw{};
    uint64_t full_head_waiting_frames{},actor_heading_samples{},actor_heading_failures{};
    std::array<uint64_t,4> look_identity{};
#endif
    uint64_t near_clip_writes{},near_clip_rejected{};
    float last_stock_near_clip{};
#endif
#ifdef WUWA_SELF_CLEARANCE
    wuwa_self::Solver self_solver;
#endif
#ifdef WUWA_WORLD_COLLISION
    wuwa_collision::Solver collision_solver;
    wuwa_joint::Solver joint_solver;
    wuwa_action_state::Source action_state_source;
    wuwa_water_view::Framing water_framing_;
    wuwa_native_sprint::Source sprint_source;
    wuwa_follow_trace::Trace follow_trace;
    wuwa_idle_trace::Trace idle_trace_;
    wuwa_idle_trace::Entry pending_idle_;
#ifdef WUWA_ACTION_POSE_TRACE
    wuwa_action_trace::Entry pending_action_trace_;
    bool action_trace_due_{};
#endif
#ifdef WUWA_ACTION_IDLE
    wuwa_action_idle::Policy action_idle_;
    wuwa_action_idle::Result action_idle_result_;
    uint64_t view_guard_fallback_since_{};
#endif
    wuwa_ground_trace::Trace ground_trace_;
    wuwa_ground_framing::Policy ground_framing_;
    bool ground_framing_input_{};
    wuwa_ground_recovery::Policy ground_recovery_;
    bool pending_ground_trace_{};
    wuwa_sprint::Lowering action_lowering;
    uint64_t attack_preview_frames{};
    uint64_t sprint_lowering_frames{};
    uint64_t action_lowering_frames{};
    float attack_preview_last_cm{};
    wuwa_action_anchor::Policy action_anchor;
    bool climb_anchor_active{};
    uint64_t automatic_swim_follow_frames{},stabilized_climb_frames{};
    uint64_t climb_stock_fallbacks{},swim_stock_fallbacks{};
    uint64_t swim_entries{},swim_entry_samples{},swim_entry_fallbacks{};
    bool previous_swim_guard{};
    bool previous_climb_correction{true};
    uint64_t climb_correction_bypassed_frames{};
    uint64_t compact_climb_world_frames{};
    uint64_t compact_first_person_world_frames{};
    uint64_t collision_tick{};
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
    wuwa_animated_head::Source head_source;
#if defined(WUWA_SETTINGS_PANEL) && defined(WUWA_SELF_CLEARANCE)
    wuwa_shoulder_action::Composition shoulder_composition_{source_reader_};
#endif
#endif
    DWORD view_thread{};
    unsigned stable_frames{};
    uint64_t stable_since{},last_scene{};
    bool window_attempted{};
    uintptr_t stable_player{};
    wuwa_anchor::Snapshot stable_anchor;
    uintptr_t last_custom_player{},last_custom_controller{},last_custom_manager{},last_custom_target{},last_custom_pawn{};
    uint64_t last_custom_tick{},last_custom_generation{},fast_character_rebinds{};
    bool returning_from_game_camera{};
    uint64_t same_target_resumes{};
    uint64_t observer_eye_unrefined_frames{};
    struct MainTiming {
        uint64_t tick{},gap_us{},wait_us{},work_us{};
        const char* reason{};
    };
    std::array<MainTiming,64> slow_main_{};
    uint64_t slow_main_count_{},last_main_entry_us_{};
    struct TimingTotals {
        uint64_t count{},total_us{},peak_us{};
        std::array<uint64_t,6> histogram{};
        void add(uint64_t us){
            ++count;total_us+=us;peak_us=(std::max)(peak_us,us);
            const std::array<uint64_t,5> bounds{250,500,1000,2000,5000};
            ++histogram[std::lower_bound(bounds.begin(),bounds.end(),us)-bounds.begin()];
        }
        void report(std::ostream& out)const{
            out<<"{\"samples\":"<<count<<",\"total_us\":"<<total_us<<",\"peak_us\":"<<peak_us
               <<",\"mean_us\":"<<(count?static_cast<double>(total_us)/count:0)<<",\"upper_bounds_us\":[250,500,1000,2000,5000],\"buckets\":[";
            for(size_t i=0;i<histogram.size();++i){if(i)out<<',';out<<histogram[i];}out<<"]}";
        }
    } main_work_,main_wait_;
    std::array<TimingTotals,2> joint_work_;
    std::array<uint64_t,2> joint_queries_{};
    struct MainOutcome {
        uint64_t tick{};
        int mode{};
        bool panel{},written{},stock_fallback{},native_eye{};
        const char* reason{};
        wuwa_native::Pose stock{},rendered{};
        float stock_fov{},render_fov{};
        bool model_eye{};
    };
    std::array<MainOutcome,96> main_outcomes_{};
    uint64_t main_outcome_count_{};
    static uint64_t timing_us(){
        static const auto frequency=[] {LARGE_INTEGER value{};QueryPerformanceFrequency(&value);return value.QuadPart;}();
        LARGE_INTEGER value{};QueryPerformanceCounter(&value);
        return static_cast<uint64_t>(static_cast<double>(value.QuadPart)*1000000.0/frequency);
    }
#ifdef WUWA_SETTINGS_PANEL
    struct FreeLookExit {
        uintptr_t pawn{};
        uint64_t generation{},last_tick{},start{};
        std::array<float,3> rotation{};
        bool was_active{};
    } free_look_exit_;
    struct SuizheLook {
        std::array<uint64_t,4> owner{};
        uint64_t frame_us{};
        float pitch{},yaw{};
    } suizhe_look_;
    wuwa_eye_height::Transition eye_height_transition_;
    wuwa_body_look::IdleHairClearance idle_hair_clearance_;
    wuwa_fp_framing::Policy view_framing_;
    uint64_t suizhe_look_frames_{},suizhe_mouse_frames_{},suizhe_stick_frames_{};
#endif
    wuwa_gameplay::State stable_guard;
    std::array<uint64_t,5> role_counts{};
    std::array<Observation,32> observations{};
    size_t observation_count{};
    uint64_t observation_changes{};
    Observation latest;
    // A controller handoff changes camera ownership even if the pawn stays alive.
    static bool same_anchor_owner(const wuwa_anchor::Snapshot& a,const wuwa_anchor::Snapshot& b){
        return a.controller==b.controller&&a.pawn==b.pawn&&a.root==b.root;
    }
    void reset_tracking(bool preserve_transition=false) {
#ifdef WUWA_SETTINGS_PANEL
        idle_cinema_.reset();wuwa_settings::clear_idle_cinema();
        wuwa_fp_sensory::mailbox.clear();
#endif
#ifdef WUWA_ACTION_IDLE
        action_idle_.reset();action_idle_result_={};view_guard_fallback_since_=0;
#endif
#ifdef WUWA_SETTINGS_PANEL
        free_look_exit_={};
        suizhe_look_={};
        eye_height_transition_.reset();idle_hair_clearance_.reset();view_framing_.reset();last_air_dodge_tick_=0;wuwa_settings::dot_eligible=false;
#endif
#ifdef WUWA_WORLD_COLLISION
        idle_trace_.reset_tracking();pending_idle_={};ground_trace_.reset_tracking();pending_ground_trace_=false;ground_framing_.reset();ground_framing_input_=false;ground_recovery_.reset();
#endif
#ifdef WUWA_SETTINGS_PANEL
        body_follow.cancel();if(!preserve_transition)transition.reset();transition_joint.reset();full_camera.reset();
        wuwa_shoulder_action::control.publish({});
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
        head_source.reset();
#ifdef WUWA_SETTINGS_PANEL
        character_look.reset();face_look.reset();full_look.reset();head_position.reset();full_head_calibrated=false;full_head_identity={};
        actor_heading_ready=false;look_identity={};sway.reset();swim_sway.reset();swim_eye.reset();climb_view.reset();observer_eye.reset();torso_eye.reset();
        wuwa_settings::observer_eye_stabilized=false;
#endif
#endif
#ifdef WUWA_SELF_CLEARANCE
        self_solver.reset();
#endif
#ifdef WUWA_WORLD_COLLISION
        collision_solver.reset();collision_tick=0;joint_solver.reset();action_anchor.reset();
        action_lowering.reset();attack_preview_last_cm=0;climb_anchor_active=false;previous_swim_guard=false;
#ifdef WUWA_SETTINGS_PANEL
        shoulder_env.reset();
#endif
#endif
    }
#ifdef WUWA_SETTINGS_PANEL
    void update_combat_view(const wuwa_settings::Values& settings,const wuwa_combat::State& combat,
                            const wuwa_anchor::Snapshot& anchor,uint64_t now,uint64_t transition_now){
        const int mode=settings.combat_view_mode;
        const bool in_battle=combat_policy.update(mode!=0,combat,anchor.pawn,anchor.root,transition_now);
        // Character rebinding and focus loss also reset the desktop session.
        // Only a player choice supersedes the saved pre-battle view.
        if(combat_return_mode_&&input.manual_choices.load()!=combat_choice_at_entry_){
            combat_return_mode_=0;
            ++combat_manual_changes_;
        }
        if(!in_battle){
            combat_episode_=false;
            if(!combat_return_mode_)return;
            const int restore=combat_return_mode_;
            combat_return_mode_=0;
            if(!(restore==3?settings.enable_first_person:settings.enable_shoulder))return;
            input.switch_view(restore,now);
            ++combat_restores_;
        }else{
            if(!combat.valid||!combat.active||combat_episode_)return;
            combat_episode_=true;
            const int before=input.cycle_base();
            if(before!=3&&!(mode==3&&(before==4||before==5)))return;
            combat_choice_at_entry_=input.manual_choices.load();
            combat_return_mode_=before;
            input.switch_view(mode==1&&settings.enable_shoulder?4:0,now);
            ++combat_switches_;
        }
        cache.valid=false;
        reset_tracking(true);
        combat_blending_=true;
    }
#endif
    void observe(uintptr_t player,const wuwa_anchor::Snapshot& anchor,const wuwa_gameplay::State& guard) {
        const bool changed=!observation_changes || latest.player!=player ||
            latest.anchor.controller!=anchor.controller || latest.anchor.pawn!=anchor.pawn || latest.anchor.root!=anchor.root ||
            !wuwa_gameplay::same_identity(latest.guard,guard) || latest.guard.pending!=guard.pending ||
            std::strcmp(latest.anchor.status,anchor.status)!=0 || std::strcmp(latest.guard.reason,guard.reason)!=0;
        latest={GetTickCount64(),player,anchor,guard};
        if (!changed) return;
        ++observation_changes;
        // Retain bounded state transitions using values already read by the guards.
        if (observation_count<observations.size()) observations[observation_count++]=latest;
    }
    static void report_observation(std::ostream& file,const Observation& value) {
        file << "{\"tick\":" << value.tick << ",\"player\":" << capture::quoted(capture::hex(value.player))
             << ",\"controller\":" << capture::quoted(capture::hex(value.anchor.controller))
             << ",\"pawn\":" << capture::quoted(capture::hex(value.anchor.pawn))
             << ",\"root\":" << capture::quoted(capture::hex(value.anchor.root))
             << ",\"actor_readable\":" << (value.anchor.actor_readable ? "true" : "false")
             << ",\"anchor_status\":" << capture::quoted(value.anchor.status)
             << ",\"manager\":" << capture::quoted(capture::hex(value.guard.manager))
             << ",\"target\":" << capture::quoted(capture::hex(value.guard.target))
             << ",\"pawn_vtable\":" << capture::quoted(capture::hex(value.guard.pawn_vtable))
             << ",\"pawn_class\":" << capture::quoted(capture::hex(value.guard.pawn_class))
             << ",\"target_vtable\":" << capture::quoted(capture::hex(value.guard.target_vtable))
             << ",\"target_class\":" << capture::quoted(capture::hex(value.guard.target_class))
             << ",\"pending_target\":" << capture::quoted(capture::hex(value.guard.pending))
             << ",\"guard_reason\":" << capture::quoted(value.guard.reason) << '}';
    }
public:
#ifdef WUWA_TYPED_SHOULDER_PROBE
    static constexpr bool observed_camera_profile=true;
#else
    static constexpr bool observed_camera_profile=false;
#endif
    wuwa_window::Context input;
#ifdef WUWA_SELF_CLEARANCE
    uint64_t self_avoided{},self_fallbacks{},self_world_conflicts{},first_person_queries_preserved{};
    float last_self_move{},max_self_move{};
    const char* last_self_part{"NONE"};
    const char* self_reason{"NOT_ACTIVE"};
#endif
#ifdef WUWA_WORLD_COLLISION
    wuwa_native_collision::Backend collision_backend;
    wuwa_shoulder_trace::Trace shoulder_collision_trace;
    uint64_t collision_retractions{},collision_stock_fallbacks{};
#ifdef WUWA_SETTINGS_PANEL
    wuwa_shoulder_env::Controller shoulder_env;
    wuwa_shoulder_env::SideArcSmoother side_arc;
#endif
#endif
    wuwa_native::Solver::Profile profile{200,30,40,5,0,0};
    static constexpr wuwa_native::Solver::Profile first_person_profile{0,0,0,
        wuwa_first_person::base_forward,0,wuwa_first_person::base_up};
    static wuwa_native::Solver::Profile shoulder_profile(int height_tenths_cm,float stock_height){
        return {200,wuwa_shoulder_view::camera_height(height_tenths_cm,stock_height),40,5,0,0};
    }
#ifdef WUWA_SIDE_FIXTURE
    bool fixture_body_follow{true};
    // Existing geometry fixtures exercise settled views; transition fixtures opt into production timing.
    uint64_t fixture_transition_duration{},fixture_transition_tick{};
#ifdef WUWA_SETTINGS_PANEL
    std::optional<wuwa_fp_dynamics::Result> fixture_fp_dynamics;
    std::optional<wuwa_combat::State> fixture_combat;
#endif
#endif
    uint64_t transition_time(uint64_t now)const{
#ifdef WUWA_SIDE_FIXTURE
        if(fixture_transition_tick)return fixture_transition_tick;
#endif
        return now;
    }
    uint64_t transition_duration()const{
#ifdef WUWA_SIDE_FIXTURE
        return fixture_transition_duration;
#else
        return wuwa_transition::duration_ms;
#endif
    }
    uint64_t calls{},writes{},main_begins{},scenes{},supporting_writes{},cached_writes{};
    std::array<uint64_t,8> blocked{};
    std::atomic<bool> enabled{false},fatal{false},live_world_settled{false};
    const char* reason{"WAITING_FOR_MAIN_VIEW"};
    wuwa_gameplay::State last_guard;
    uint64_t changed_positions{};
    uint64_t first_person_writes{},first_person_blocked{};
    float last_base_eye_height{};
    float last_first_person_pitch{},last_first_person_forward{};
    uintptr_t topology_asset_{};wuwa_bone_names::Name topology_asset_name_{};int topology_family_{};
    wuwa_render_witness::Frame pending_render_identity_{};
    uint64_t actor_eye_tick_{};
    wuwa_native::Pose actor_eye_pose_{};
    float actor_eye_fov_{};
#ifdef WUWA_DEVELOPER
    wuwa_developer::Camera developer_camera_;
    wuwa_developer::Telemetry developer_pending_;
    uint64_t developer_cache_tick_{};
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
    explicit Pipeline(wuwa_anchor::Reader head_reader=&wuwa_anchor::copy,
        wuwa_anchor::Reader body_reader=&wuwa_anchor::copy,wuwa_tick_body::Writer body_writer=&wuwa_tick_body::compare_write):
        source_reader_(head_reader),
#ifdef WUWA_SETTINGS_PANEL
        body_follow(body_reader,body_writer),combat_source(head_reader),
#endif
#ifdef WUWA_WORLD_COLLISION
        action_state_source(head_reader),sprint_source(head_reader),
#endif
        head_source(head_reader) {input.session=&session;
#if defined(WUWA_SETTINGS_PANEL) && defined(WUWA_BODY_ENGINE_REQUEST)
            body_follow.use_engine_requests(true);
#endif
#ifdef WUWA_SETTINGS_PANEL
            input.rotation_owner=this;input.release_rotation=+[](void* owner){static_cast<Pipeline*>(owner)->release_body_control();};
#endif
        }
#else
    Pipeline():source_reader_(&wuwa_anchor::copy) { input.session=&session; }
#endif
    void stop() {
        wuwa_render_witness::bus.clear();
#ifdef WUWA_BODY_MANAGED_FACING
        wuwa_view_guard::guard.clear();
#endif
#ifdef WUWA_SETTINGS_PANEL
        wuwa_shoulder_zoom::control.publish({});
        wuwa_shoulder_action::control.publish({});
        wuwa_swim_surface::state.publish({});
        body_follow.cancel();
#endif
        wuwa_fade::gate.clear();
        enabled.store(false); input.eligible.store(false); input.enabled.store(false);
        std::scoped_lock lock(mutex); input.reset(); cache.valid=false;
        reset_tracking();
#if defined(WUWA_SETTINGS_PANEL)&&defined(WUWA_ANIMATED_HEAD_PROBE)
        character_look.reset();face_look.reset();full_look.reset();look_identity={};
#endif
#ifdef WUWA_SETTINGS_PANEL
        wuwa_settings::follow_state=wuwa_settings::FollowState::off;
        wuwa_settings::swimming_auto_follow=false;
#endif
#ifdef WUWA_SELF_CLEARANCE
        self_solver.reset();
#endif
#ifdef WUWA_WORLD_COLLISION
        collision_solver.reset();collision_tick=0;
        joint_solver.reset();
        action_lowering.reset();attack_preview_last_cm=0;
        action_anchor.reset();
        climb_anchor_active=false;previous_swim_guard=false;
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
        head_source.reset();
#endif
    }
    DWORD thread() const { std::scoped_lock lock(mutex); return view_thread; }
    uint64_t write_count() const { std::scoped_lock lock(mutex); return writes; }
    static bool write(wuwa_native::ViewHeader* output,const wuwa_native::Pose& pose,float fov_override=0,bool verified_render_fov=false) noexcept {
        MEMORY_BASIC_INFORMATION page{};
        if (!VirtualQuery(output,&page,sizeof(page)) || page.State!=MEM_COMMIT || page.Type!=MEM_PRIVATE ||
            (page.Protect&PAGE_GUARD) || (page.Protect&0xff)!=PAGE_READWRITE) return false;
        const auto offset=reinterpret_cast<uintptr_t>(output)-reinterpret_cast<uintptr_t>(page.BaseAddress);
        const auto bytes=fov_override?sizeof(wuwa_native::ViewHeader):sizeof(pose);
        if (offset>=page.RegionSize || bytes>page.RegionSize-offset ||
            (fov_override && (!std::isfinite(fov_override)||(verified_render_fov?
                (fov_override<=1||fov_override>=179):(fov_override<50||fov_override>140))))) return false;
        __try { std::memcpy(&output->pose,&pose,sizeof(pose));
            if(fov_override)output->fov=static_cast<float>(fov_override);return true; }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
    bool process(uintptr_t player,wuwa_native::ViewHeader* output,const wuwa_native::ViewHeader& original,
                 uintptr_t site,int32_t pass,int32_t index,const wuwa_projection::Stack& stack,uintptr_t base,
                 HWND candidate,bool write_approved) {
#ifdef WUWA_SETTINGS_PANEL
        if(wuwa_tick_body::in_rotation)return false;
#endif
        if (!enabled.load() || fatal.load()) return false;
        const auto role=wuwa_projection::classify(site,pass,index,stack);
        const auto entry=role==wuwa_projection::Role::begin_main?timing_us():0;
        std::scoped_lock lock(mutex);
        struct MainSample {
            Pipeline& owner;
            uint64_t entry{},locked{},gap{};
            uint64_t writes_before{};
            const wuwa_native::ViewHeader& stock;
            const wuwa_native::ViewHeader* output;
            ~MainSample(){
                if(!entry)return;
                const auto work=timing_us()-locked,wait=locked-entry;
                owner.main_work_.add(work);owner.main_wait_.add(wait);
                if(gap>=50000||work>=5000||wait>=2000)
                    owner.slow_main_[owner.slow_main_count_++%owner.slow_main_.size()]={GetTickCount64(),gap,wait,work,owner.reason};
                const bool written=owner.writes!=writes_before;
#ifdef WUWA_SETTINGS_PANEL
                if(!written){
                    owner.idle_cinema_.reset();wuwa_settings::clear_idle_cinema();
                    wuwa_fp_sensory::mailbox.clear();
                }
#endif
                const bool fallback=written&&owner.cache.stock_fallback;
                const int mode=owner.input.desired_mode.load();
                bool panel{};
                bool native_eye{};
                bool model_eye{};
#ifdef WUWA_ANIMATED_HEAD_PROBE
                native_eye=owner.head_source.native_eye_active();
                model_eye=owner.head_source.model_eye_selected();
#endif
#ifdef WUWA_SETTINGS_PANEL
                panel=owner.input.panel_open();
#ifdef WUWA_ANIMATED_HEAD_PROBE
                const auto now=GetTickCount64();
                const bool transition=written&&owner.cache.transition_rotation;
                const bool stock_view=fallback&&!(mode!=3&&owner.cache.native_shoulder);
                const bool mask_requested=mode==3&&written&&!stock_view&&!transition&&owner.cache.first_person_custom&&
                    wuwa_settings::store.get().hide_head;
                wuwa_settings::diagnostics.frame(now,mode,written,stock_view,transition,owner.reason,
                    mask_requested,mask_requested&&owner.head_source.current_mask_active(now),
                    owner.head_source.mesh_identity(),owner.head_source.asset_identity());
#endif
                if(mode==3&&(fallback||!written)&&owner.last_custom_tick&&owner.last_custom_pawn&&
                   owner.topology_family_==78&&!panel&&owner.main_outcome_count_&&owner.main_outcomes_[(owner.main_outcome_count_-1)%owner.main_outcomes_.size()].written){
                    owner.mecha_drop_tick_=GetTickCount64();
                    owner.mecha_drop_reason_=fallback?"STOCK_FALLBACK":owner.reason;
                }
#endif
                const auto count=owner.main_outcome_count_;
                const auto size=owner.main_outcomes_.size();
                const auto& prev=owner.main_outcomes_[(count?count-1:0)%size];
                if(!count||prev.written!=written||prev.stock_fallback!=fallback||prev.panel!=panel||
                   prev.mode!=mode||prev.reason!=owner.reason||prev.native_eye!=native_eye||
                   prev.stock_fov!=stock.fov||prev.render_fov!=(written?output->fov:stock.fov)||prev.model_eye!=model_eye)
                    owner.main_outcomes_[owner.main_outcome_count_++%size]=
                        {GetTickCount64(),mode,panel,written,fallback,native_eye,owner.reason,stock.pose,written?output->pose:stock.pose,
                            stock.fov,written?output->fov:stock.fov,model_eye};
            }
        } sample{*this,entry,entry?timing_us():0,entry&&last_main_entry_us_&&entry>=last_main_entry_us_?entry-last_main_entry_us_:0,
                 writes,original,output};
        if(entry)last_main_entry_us_=entry;
        if (!enabled.load() || fatal.load()) return false;
        ++calls;
        if (!write_approved) { ++blocked[7]; reason="CAMERA_WRITE_NOT_APPROVED"; return false; }
        wuwa_render_witness::MainUpdate render_update(role==wuwa_projection::Role::begin_main?&wuwa_render_witness::bus:nullptr);
#ifdef WUWA_BODY_MANAGED_FACING
        wuwa_view_guard::Frame view_guard_frame(role==wuwa_projection::Role::begin_main);
#endif
#ifdef WUWA_SETTINGS_PANEL
        const auto body_preference=wuwa_settings::store.body_preference();
        body_follow.configure(body_follow_available()&&body_preference.enabled,body_preference.revision);
        struct BodyFrame {wuwa_tick_body::Controller* controller;bool accepted{};
            ~BodyFrame(){if(controller&&!accepted)controller->cancel();}} body_frame{role==wuwa_projection::Role::begin_main?&body_follow:nullptr};
#endif
        wuwa_fade::Frame fade_frame(wuwa_fade::gate,role==wuwa_projection::Role::begin_main);
        ++role_counts[static_cast<size_t>(role)];
        if (role==wuwa_projection::Role::blocked) { ++blocked[0]; return false; }
#ifdef WUWA_SELF_CLEARANCE
        // Gameplay and animation queries never receive a transitional render pose.
        if(role==wuwa_projection::Role::cached_query){
            ++first_person_queries_preserved;return false;
        }
#endif
        if (!wuwa_native::valid(original)) { ++blocked[1]; reason="INVALID_VIEW_HEADER"; fatal.store(true); return false; }
        auto anchor=wuwa_anchor::read(player,true);
        uintptr_t preview_owner{};
#ifdef WUWA_SETTINGS_PANEL
        preview_owner=wuwa_panel_cursor::control.preview_owner();
#endif
        auto guard=wuwa_gameplay::read(anchor,base,true,&wuwa_anchor::copy,observed_camera_profile,preview_owner);
#ifdef WUWA_SETTINGS_PANEL
        if(role==wuwa_projection::Role::begin_main)cursor_presence.observe(guard.allowed,guard.cursor_visible);
#endif
        last_guard=guard;
        observe(player,anchor,guard);
        if (std::strstr(anchor.status,"READ_FAILED") || std::strstr(guard.reason,"READ_FAILED") ||
            std::strcmp(anchor.status,"ROOT_POSITION_INVALID")==0) {
            // A despawning pawn can briefly become unreadable during a legitimate character switch.
            // Reacquire only data; executable fingerprints and installed hooks remain unchanged.
            reason="WAITING_FOR_READABLE_ACTOR_CAMERA";input.eligible=false;stable_frames=0;
            returning_from_game_camera=false;
            input.suspend(role==wuwa_projection::Role::begin_main);cache.valid=false;reset_tracking();return false;
        }
        const auto now=GetTickCount64();
        const auto transition_now=transition_time(now);
        if (role==wuwa_projection::Role::scene) {
            ++scenes;
            if (!view_thread) view_thread=GetCurrentThreadId();
            if (candidate && guard.allowed && (!input.installed.load() || input.window != candidate)) {
                if (wuwa_window::install(input, candidate)) {
                    window_attempted = true;
                } else if (!window_attempted) {
                    DWORD owner_pid{};
                    const DWORD owner_tid = GetWindowThreadProcessId(candidate, &owner_pid);
                    if (owner_pid == GetCurrentProcessId() && owner_tid == GetCurrentThreadId()) {
                        window_attempted = true;
                        reason = "GAME_WINDOW_THREAD_OR_INSTALL_FAILED_NO_RETRY"; ++blocked[2]; fatal.store(true); return false;
                    }
                }
            }
        }
        const bool same_camera_owner=last_custom_tick&&last_custom_player==player&&last_custom_pawn==anchor.pawn&&
            last_custom_controller==anchor.controller&&last_custom_manager==guard.manager&&
            last_custom_generation==session.selection().generation&&same_anchor_owner(stable_anchor,anchor);
#if defined(WUWA_SETTINGS_PANEL) && defined(WUWA_ANIMATED_HEAD_PROBE)
        if(wuwa_client::update40()&&same_camera_owner&&session.selection().mode==3&&topology_family_==78&&
           !guard.allowed&&!input.panel_open()&&last_custom_target==stable_guard.target&&
           wuwa_gameplay::mecha_blend(guard,stable_guard,base,source_reader_)){
            const auto signal=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
            if(signal.status==1&&(signal.dynamic_flags&wuwa_mecha::stunt)&&
               wuwa_form_mesh::state.read(anchor,base,source_reader_).mecha){
                // Retain the render lease only. Input dispatch continues to use the actual game guard.
                guard=stable_guard;guard.camera_input_active=false;++mecha_blend_frames_;
            }
        }
        // A stunt can lock controls while retaining the same gameplay camera. Only keep rendering.
        if(same_camera_owner&&session.selection().mode==3&&guard.readable&&!guard.allowed&&!guard.pending&&
           guard.target==last_custom_target&&!guard.cursor_visible&&!input.panel_open()&&
           (guard.ignore_move||guard.ignore_look)&&topology_family_==78){
            const auto signal=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
            if(signal.status==1&&(signal.dynamic_flags&wuwa_mecha::stunt)&&
               wuwa_form_mesh::state.read(anchor,base,source_reader_).mecha){
                const auto stunt=wuwa_gameplay::read(anchor,base,true,&wuwa_anchor::copy,observed_camera_profile,0,true);
                if(stunt.allowed&&stunt.manager==guard.manager&&stunt.target==guard.target){
                    guard=stunt;++mecha_stunt_locks_;
                }
            }
        }
#endif
        if (!guard.allowed || !anchor.actor_readable || !input.installed.load() || !input.enabled.load()) {
            returning_from_game_camera=input.installed&&input.enabled&&anchor.actor_readable&&same_camera_owner&&
                (std::strcmp(guard.reason,"CAMERA_TRANSITION")==0||std::strcmp(guard.reason,"UNSUPPORTED_NATIVE_CAMERA_TARGET")==0);
#ifdef WUWA_SETTINGS_PANEL
            // A scripted camera owns the intervening view. Resume from that live view,
            // even when the remembered selection and character have not changed.
            if(last_custom_tick&&!guard.allowed&&
               std::strcmp(guard.reason,"UNSUPPORTED_NATIVE_CAMERA_TARGET")==0)
                transition.reset(true);
            wuwa_settings::follow_state=wuwa_settings::FollowState::off;
            wuwa_settings::swimming_auto_follow=false;
#ifdef WUWA_ANIMATED_HEAD_PROBE
            character_look.reset();face_look.reset();look_identity={};
#endif
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
            head_source.reset();
#endif
            ++blocked[3]; reason=guard.allowed ? "GAME_WINDOW_NOT_FOREGROUND_OR_READY" : guard.reason;
#ifdef WUWA_SETTINGS_PANEL
            wuwa_settings::gamepad_cycle_allowed.store(false,std::memory_order_release);
            wuwa_settings::gamepad_cycle_requests.store(0,std::memory_order_release);
#endif
            input.eligible.store(false); stable_frames=0; input.suspend(role==wuwa_projection::Role::begin_main); cache.valid=false;reset_tracking();return false;
        }
        if (GetCurrentThreadId()!=view_thread) { ++blocked[4]; reason="OTHER_VIEW_THREAD"; return false; }
#ifdef WUWA_FIRST_PERSON_PROBE
#ifdef WUWA_SETTINGS_PANEL
        const bool fp_module_enabled=wuwa_settings::store.get().enable_first_person;
#else
        constexpr bool fp_module_enabled=true;
#endif
        const bool wants_first=fp_module_enabled&&(input.desired_mode.load()==3 || session.selected_mode()==3);
        if (wants_first && (!anchor.base_eye_readable || !wuwa_anchor::vector_valid(anchor.eye_candidate))) {
            returning_from_game_camera=false;
            ++first_person_blocked; cache.valid=false;
            reason="FIRST_PERSON_WAITING_FOR_VALID_EYE_CANDIDATE"; return false;
        }
#endif
        const bool same_stable_pair=stable_player==player && same_anchor_owner(stable_anchor,anchor) &&
            wuwa_gameplay::same_identity(stable_guard,guard);
        const bool same_target_return=returning_from_game_camera&&same_camera_owner&&same_stable_pair&&guard.target==last_custom_target;
        returning_from_game_camera=false;
        if(same_target_return){
            // The normal guard admitted the returning target. Rebuild the view from live data.
            stable_frames=3;stable_since=last_scene=now;input.eligible_at=now;input.eligible=true;++same_target_resumes;
        }
        if(role==wuwa_projection::Role::scene){
#ifdef WUWA_SETTINGS_PANEL
            const auto live_cfg=wuwa_settings::store.get();
            const bool any_camera_enabled=live_cfg.enable_first_person||live_cfg.enable_shoulder;
            const bool can_gamepad_cycle=any_camera_enabled&&input.foreground()&&live_cfg.gamepad_cycle_view&&!input.panel_open()&&input.time_allows(now)&&
                ((input.eligible.load()&&now-input.eligible_at.load()<500)||
                 session.selected_mode()==3||session.selected_mode()==4||session.selected_mode()==5);
            wuwa_settings::gamepad_cycle_allowed.store(can_gamepad_cycle,std::memory_order_release);
            if(can_gamepad_cycle&&wuwa_settings::gamepad_cycle_requests.exchange(0,std::memory_order_acq_rel)>0){
                input.choose(wuwa_keys::next_camera_mode(input.cycle_base(),
                    live_cfg.enable_first_person,live_cfg.enable_shoulder),now);
            }
#endif
#ifdef WUWA_SETTINGS_PANEL
            if(!live_cfg.enable_first_person)wuwa_switch_fade::state.clear();
            else
#endif
            input.commit_fade(now);
        }
        const auto current_selection=session.selection();
        const bool fast_rebind=!same_stable_pair&&last_custom_tick&&now>=last_custom_tick&&now-last_custom_tick<=1500&&
            last_custom_player==player&&last_custom_controller==anchor.controller&&last_custom_manager==guard.manager&&
            current_selection.generation==last_custom_generation&&
            (current_selection.mode==3||current_selection.mode==4||current_selection.mode==5);
        if (!same_stable_pair) {
            const bool fp_swap=fast_rebind&&current_selection.mode==3;
#ifdef WUWA_ANIMATED_HEAD_PROBE
            const bool kept_masked_head=fp_swap&&head_source.had_recent_mask(now);
#endif
#ifdef WUWA_WORLD_COLLISION
            const bool kept_framing_input=fp_swap&&ground_framing_input_;
            const float kept_framing_pull=fp_swap?ground_framing_.pull():0.0f;
#endif
#ifdef WUWA_SETTINGS_PANEL
            const auto kept_idle_hair=fp_swap?idle_hair_clearance_:wuwa_body_look::IdleHairClearance{};
#endif
            reset_tracking();
#ifdef WUWA_SETTINGS_PANEL
            if(fp_swap)idle_hair_clearance_=kept_idle_hair;
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
            head_source.reset();
            if(kept_masked_head)head_source.arm_swap_grace(now+250);
#endif
#ifdef WUWA_WORLD_COLLISION
            if(fp_swap){
                ground_framing_input_=kept_framing_input;
                if(kept_framing_pull>0.0f)ground_framing_.arm_swap_pull(kept_framing_pull,now);
            }
#endif
            stable_frames=0;input.eligible.store(false);cache.valid=false;
            if(fast_rebind){
                stable_player=player;stable_anchor=anchor;stable_guard=guard;
                stable_frames=3;stable_since=now;input.eligible_at=now;input.eligible=true;++fast_character_rebinds;
            }else input.suspend(role==wuwa_projection::Role::begin_main);
            if (!fast_rebind&&role!=wuwa_projection::Role::scene) {
                reason="WAITING_FOR_STABLE_ACTOR_CAMERA_SCENE"; ++blocked[5]; return false;
            }
        }
        if (role==wuwa_projection::Role::scene) {
#ifdef WUWA_CONFIGURABLE_SHOULDER
            if (last_scene && now-last_scene>1500 && !same_stable_pair) {
                reset_tracking();
#ifdef WUWA_SETTINGS_PANEL
                // Reacquire from the live stock view after a real scene interruption with identity change.
                if(last_custom_tick)transition.reset(true);
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
                head_source.reset();
#endif
                stable_frames=0; input.eligible.store(false); input.suspend(role==wuwa_projection::Role::begin_main); cache.valid=false;
            }
#endif
            last_scene=now;
            if (!stable_frames) stable_since=now;
            stable_player=player; stable_anchor=anchor; stable_guard=guard;
            if (++stable_frames>=3) { input.eligible_at.store(now); input.eligible.store(true); }
        }
        if (stable_frames<3) { reason="WAITING_FOR_THREE_STABLE_SCENE_FRAMES"; ++blocked[5]; return false; }
        if (!live_world_settled.load(std::memory_order_relaxed) && now>=stable_since && now-stable_since>=2500)
            live_world_settled.store(true,std::memory_order_release);
#ifdef WUWA_SETTINGS_PANEL
        auto settings=wuwa_settings::store.active();
        if(!settings.enable_first_person){
            if(input.desired_mode.load()==3)input.desired_mode.store(0);
            if(session.selected_mode()==3){
                (void)session.select(0);input.selected(0,now);release_body_control();
                wuwa_fade::gate.clear();
#ifdef WUWA_ANIMATED_HEAD_PROBE
                head_source.reset();
#endif
                transition.reset(true);cache.valid=false;reset_tracking();
            }
        }
        if(!settings.enable_shoulder){
            const auto d=input.desired_mode.load();
            if(d==4||d==5)input.desired_mode.store(0);
            const auto sm=session.selected_mode();
            if(sm==4||sm==5){
                (void)session.select(0);input.selected(0,now);
                wuwa_shoulder_action::control.publish({});
                wuwa_shoulder_zoom::control.publish({});
                transition.reset(true);cache.valid=false;reset_tracking();
            }
        }
        if(!settings.enable_first_person&&!settings.enable_shoulder){
            wuwa_fade::gate.clear();
            wuwa_settings::follow_state=wuwa_settings::FollowState::off;
            wuwa_settings::swimming_auto_follow=false;
            wuwa_settings::dot_eligible=false;
            wuwa_settings::combat_status=wuwa_settings::CombatStatus::off;
            cache.valid=false;
            reason="CAMERA_MODULES_DISABLED_BY_USER";
            return false;
        }
        const auto form_view=wuwa_form_mesh::state.read(anchor,base,source_reader_);
        settings=wuwa_settings::store.select_form(form_view.mecha);
        const bool transformed=form_view.kind!=wuwa_form_mesh::Kind::normal;
        const int combat_mode=settings.combat_view_mode;
        const bool combat_enabled=!transformed&&combat_mode!=0;
        wuwa_combat::State combat;
        if(role==wuwa_projection::Role::begin_main&&transformed&&settings.shoulder_action_camera&&
           (current_selection.mode==4||current_selection.mode==5)){
            // Read battle state for framing only. A form change must not change view ownership.
#ifdef WUWA_SIDE_FIXTURE
            if(fixture_combat)combat=*fixture_combat;
            else
#endif
            combat=combat_source.read(anchor,base);
        }
        if(role==wuwa_projection::Role::begin_main&&!transformed){
            const int mode=current_selection.mode;
            const bool shoulder=(mode==4||mode==5)&&
                (settings.shoulder_action_camera||settings.shoulder_idle_cinema);
            if(combat_enabled||mode==3||shoulder){
#ifdef WUWA_SIDE_FIXTURE
                if(fixture_combat)combat=*fixture_combat;
                else
#endif
                combat=combat_source.read(anchor,base);
            }
            update_combat_view(settings,combat,anchor,now,transition_now);
            if(combat_enabled&&!combat.valid&&(combat_return_mode_||combat_mode==3||session.selected_mode()==3)){
                wuwa_settings::combat_status=wuwa_settings::CombatStatus::waiting;
                cache.valid=false;reset_tracking();transition.reset(true);wuwa_fade::gate.clear();
                reason=combat.reason;return false;
            }
        }
        const bool out_of_combat=combat.valid&&!combat.active;
        const bool combat_stock=combat_return_mode_&&session.selected_mode()==0;
        if(role==wuwa_projection::Role::begin_main){
            wuwa_settings::combat_status=!combat_enabled?wuwa_settings::CombatStatus::off:
                !combat.valid?wuwa_settings::CombatStatus::waiting:combat_stock?wuwa_settings::CombatStatus::original_view:
                wuwa_settings::CombatStatus::custom_view;
            if(combat_stock)++combat_stock_frames;
        }
#endif
#ifdef WUWA_CONFIGURABLE_SHOULDER
        const auto desired=input.desired_mode.load();
#ifdef WUWA_SETTINGS_PANEL
        bool resume_mode=(desired==4 || desired==5) && settings.enable_shoulder;
#else
        bool resume_mode=desired==4 || desired==5;
#endif
#ifdef WUWA_FIRST_PERSON_PROBE
#ifdef WUWA_SETTINGS_PANEL
        resume_mode=resume_mode || (desired==3 && settings.enable_first_person && anchor.base_eye_readable && wuwa_anchor::vector_valid(anchor.eye_candidate));
#else
        resume_mode=resume_mode || (desired==3 && anchor.base_eye_readable && wuwa_anchor::vector_valid(anchor.eye_candidate));
#endif
#endif
        const auto suspended_at=input.last_suspended_at.load();
        if (resume_mode && input.remember_selection && session.selected_mode()==0 &&
            now>=suspended_at && now-suspended_at>=100 && now-stable_since>=100 && now-last_scene<100 && input.time_allows(now)) {
            (void)session.select(desired); input.selected(desired,now); ++input.auto_resumes;
        }
#endif
        const auto selected=session.selection();
#ifdef WUWA_SETTINGS_PANEL
        if(role==wuwa_projection::Role::begin_main&&selected.mode!=3){
            const auto heading=wuwa_actor_heading::read(anchor,source_reader_);
            const bool facing_front=heading.valid&&
                std::abs(wuwa_view_angle::wrap(original.pose.rotation[1]-heading.rotation[1]))>75.0f;
            wuwa_settings::fp_entry_needs_align_fade.store(facing_front,std::memory_order_relaxed);
        }
#endif
#if defined(WUWA_SELF_CLEARANCE)||(defined(WUWA_WORLD_COLLISION)&&defined(WUWA_SETTINGS_PANEL))
        std::optional<float> viewport_aspect;
        [[maybe_unused]] const auto first_person_aspect=[&]{
            if(!viewport_aspect){
                RECT client{};
                viewport_aspect=input.window&&GetClientRect(input.window,&client)&&client.right>client.left&&client.bottom>client.top?
                    static_cast<float>(client.right-client.left)/static_cast<float>(client.bottom-client.top):16.0f/9;
            }
            return *viewport_aspect;
        };
#endif
        const bool returning_original=selected.mode==0&&transition_duration()>0&&
            transition.returning({player,anchor.pawn,anchor.root},transition_now);
#ifdef WUWA_ANIMATED_HEAD_PROBE
        bool leaving_eye=false;
        if(role==wuwa_projection::Role::begin_main){
            wuwa_render_witness::Frame witness;
            uintptr_t mesh{},asset{},type{},mesh_again{},asset_again{};
            mesh=wuwa_form_mesh::state.read(anchor,base,source_reader_).mesh;
            wuwa_bone_capture::RawPose raw,again;wuwa_eye::Transform transform;
            const bool valid=wuwa_anchor::object_pointer(mesh)&&
                wuwa_anchor::field(source_reader_,mesh,wuwa_bone_names::current_asset_offset(),asset)&&wuwa_anchor::object_pointer(asset)&&
                wuwa_anchor::field(source_reader_,mesh,0,type)&&type==base+wuwa_client::rva(wuwa_bone_names::observed_mesh_vtable_rva)&&
                wuwa_bone_capture::read_pose(mesh+0x1e0,raw,source_reader_)&&wuwa_animated_head::transform(raw,transform)&&
                wuwa_bone_capture::read_pose(mesh+0x1e0,again,source_reader_)&&raw.bytes==again.bytes&&
                (mesh_again=wuwa_form_mesh::state.read(anchor,base,source_reader_).mesh)==mesh&&
                wuwa_anchor::field(source_reader_,mesh,wuwa_bone_names::current_asset_offset(),asset_again)&&asset==asset_again;
            if(valid){
                witness.tick=now;witness.generation=selected.generation;witness.mode=selected.mode;
                witness.pawn=anchor.pawn;witness.mesh=mesh;witness.asset=asset;witness.root=anchor.pivot;
                witness.view_info=reinterpret_cast<uintptr_t>(output);witness.fov=original.fov;
                std::copy_n(original.pose.location,3,witness.eye.begin());std::copy_n(original.pose.rotation,3,witness.rotation.begin());
                std::memcpy(witness.mesh_transform.data(),raw.bytes.data(),48);
                wuwa_bone_names::Name name{};
                if(wuwa_anchor::field(source_reader_,asset,0x18,name)){
                    if(topology_asset_!=asset||std::memcmp(&name,&topology_asset_name_,sizeof(name))!=0){
                        topology_asset_=asset;topology_asset_name_=name;topology_family_=0;std::string text;
                        if(wuwa_bone_names::resolve(base,name,text,source_reader_)){
                            topology_family_=wuwa_native_eye::family(text);
                        }
                    }
                    witness.asset_family=topology_family_;
                }
            }
            pending_render_identity_=witness;
            if(selected.mode!=3){
                if(valid&&settings.hide_head&&transition_duration()&&(selected.mode!=0||returning_original)){
                    const auto previous=wuwa_render_witness::bus.read();
                    leaving_eye=previous.mask_output()&&previous.pawn==witness.pawn&&
                        previous.mesh==mesh&&previous.asset==asset;
                }
                if(!leaving_eye){wuwa_render_witness::bus.publish(witness);render_update.accept();}
            }
        }
#endif
        if(combat_stock&&!returning_original){
            cache.valid=false;combat_blending_=false;wuwa_fade::gate.clear();reason="COMBAT_OR_QUIET_INTERVAL_STOCK_VIEW";return false;
        }
#if defined(WUWA_SETTINGS_PANEL) && defined(WUWA_ANIMATED_HEAD_PROBE)
        // Render-only actor view. Leave selection, input lease, pawn mask and follow settings alone.
        const bool actor_main=role==wuwa_projection::Role::begin_main;
        if(actor_main)actor_eye_tick_=0;
        if(settings.enable_first_person && !combat_stock && !transformed && input.time_allows(now) &&
           pending_render_identity_.pawn==anchor.pawn && pending_render_identity_.mesh &&
           pending_render_identity_.generation==selected.generation &&
           (actor_main || (actor_eye_tick_ && now-actor_eye_tick_<100))){
            auto eye=original.pose;
            float eye_fov=0.f;
            if(wuwa_interaction_view::director.compose(eye,original.pose,anchor.pivot,anchor.pawn,now,&eye_fov)==2){
                wuwa_native::ApplyContext ctx{site,pass,index,3,true,true,true,true,true,false,write_approved,
                    role==wuwa_projection::Role::supporting};
                ctx.experimental_eye_candidate_approved=true;
                auto result=original;
                if(!actor_main){eye=actor_eye_pose_;eye_fov=actor_eye_fov_;}
                if(std::abs(eye.rotation[2])>0.0001f||eye_fov>0.f)ctx.full_head_rotation_approved=true;
                if(!wuwa_native::apply_solver_pose(result,eye,ctx)||!enabled.load()||
                   session.selection().generation!=selected.generation)return false;
                if(!write(output,result.pose,eye_fov,eye_fov>0.f)){reason="OWN_VIEW_OUTPUT_WRITE_FAILED";fatal.store(true);return false;}
                if(actor_main){
                    cache.valid=false;
                    actor_eye_tick_=now;
                    actor_eye_pose_=eye;
                    actor_eye_fov_=eye_fov;
                    auto actor_frame=pending_render_identity_;
                    if(eye_fov>0.f)actor_frame.fov=eye_fov;
                    std::copy_n(eye.location,3,actor_frame.eye.begin());
                    std::copy_n(eye.rotation,3,actor_frame.rotation.begin());
                    wuwa_render_witness::bus.publish(actor_frame);
                    render_update.accept();
                    fade_frame.accept(0,now,reinterpret_cast<uintptr_t>(input.window.load()));
                    if(settings.near_clip_tenths>0)
                        wuwa_near_clip::pending={this,output,anchor.pawn,selected.generation,now,settings.near_clip_tenths};
                    wuwa_interaction_view::director.confirm(now);
                }
                return true;
            }
        }
#endif
        const auto lease=input.lease_end.load();
        if (!lease&&!returning_original) {
#ifdef WUWA_SETTINGS_PANEL
            wuwa_settings::follow_state=wuwa_settings::FollowState::off;
            wuwa_settings::swimming_auto_follow=false;
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
            head_source.reset();
#endif
            cache.valid=false; ++blocked[5]; reason="ORIGINAL_WAITING_FOR_HOTKEY"; return false;
        }
        if ((!returning_original&&now>=lease) || !input.time_allows(now)) {
            input.reset(); cache.valid=false; ++blocked[5];
            reason=wuwa_window::continuous ? "CONTINUOUS_SESSION_ENDED" : "EIGHT_SECOND_LEASE_ENDED";
            return false;
        }
#ifdef WUWA_SETTINGS_PANEL
        if(selected.mode!=3){wuwa_settings::follow_state=wuwa_settings::FollowState::off;wuwa_settings::swimming_auto_follow=false;}
#endif
#ifdef WUWA_FIRST_PERSON_PROBE
        if (!returning_original&&selected.mode!=3 && selected.mode!=4 && selected.mode!=5) {
            cache.valid=false; ++blocked[5]; return false;
        }
        if (selected.mode==3 && (!anchor.base_eye_readable || !wuwa_anchor::vector_valid(anchor.eye_candidate))) {
            ++first_person_blocked; cache.valid=false;
            reason="FIRST_PERSON_EYE_CANDIDATE_INVALID"; return false;
        }
#else
        if (selected.mode!=4 && selected.mode!=5) { cache.valid=false; ++blocked[5]; return false; }
#endif
        if (cache.valid && (cache.player!=player || !same_anchor_owner(cache.anchor,anchor) ||
            !wuwa_gameplay::same_identity(cache.guard,guard))) {
            input.suspend(role==wuwa_projection::Role::begin_main);cache.valid=false;reset_tracking();reason="WAITING_FOR_STABLE_ACTOR_CAMERA";return false;
        }
#ifdef WUWA_SETTINGS_PANEL
        wuwa_idle_showcase::Output cinema_output;
        uint64_t cinema_now{},cinema_activity{};
        bool cinema_hud_wanted{};
        bool sensory_focus_allowed{};
        wuwa_gravity_view::Frame gravity;
        float arm_framing_weight{};
        float traversal_height{};
        bool air_view{};
        int air_move{-1};
        int native_move{-1};
#endif
        if (role==wuwa_projection::Role::begin_main) {
            ++main_begins;
#ifdef WUWA_ACTION_POSE_TRACE
            action_trace_due_=selected.mode==3&&!input.panel_open()&&wuwa_action_trace::trace.due(now);
            if(action_trace_due_)pending_action_trace_={};
#endif
#ifdef WUWA_ACTION_IDLE
            action_idle_result_={};
            if(selected.mode!=3)action_idle_.reset();
#endif
            cache.valid=false;
#ifdef WUWA_SETTINGS_PANEL
            cache.cinema_view=false;
            cache.interaction_view=0;
#endif
            cache.stock_fallback=false;
            cache.native_shoulder=false;
            cache.shoulder_dynamic=false;
            cache.shoulder_swimming=false;
#ifdef WUWA_WORLD_COLLISION
            collision_backend.frame_ignore=0;
#endif
            auto active_profile=profile;
            auto input_pose=original.pose;
#ifdef WUWA_SETTINGS_PANEL
            gravity=wuwa_gravity_view::read(anchor,source_reader_);
            cache.gravity_rotation=gravity.active;
            auto free_angles=wuwa_gravity_view::local_angles(input_pose,gravity);
            const int free_mouse_x=input.free_look_mouse_x.exchange(0,std::memory_order_relaxed);
            const int free_mouse_y=input.free_look_mouse_y.exchange(0,std::memory_order_relaxed);
            const bool panel_open=input.panel_open();
            const bool suizhe_first_person=form_view.suizhe&&selected.mode==3;
            const bool suizhe_manual=suizhe_first_person&&settings.free_look&&input.foreground();
            if(suizhe_manual){
                auto& look=suizhe_look_;
                const std::array<uint64_t,4> owner{anchor.pawn,form_view.mesh,form_view.asset,selected.generation};
                const bool seed=look.owner!=owner||entry<look.frame_us||entry-look.frame_us>250000;
                if(seed)
                    look={owner,entry,free_angles[0],free_angles[1]};
                look.frame_us=entry;
                const auto delta=wuwa_shoulder_action::control.take_independent_look(anchor.pawn,selected.generation,now);
                if(!panel_open&&!seed&&delta.fresh){
                    look.pitch=std::clamp(look.pitch+delta.pitch,-75.0f,75.0f);
                    look.yaw=wuwa_shoulder_action::wrap(look.yaw+delta.yaw);
                    const bool moved=delta.yaw!=0||delta.pitch!=0;
                    suizhe_mouse_frames_+=moved&&!delta.gamepad;
                    suizhe_stick_frames_+=moved&&delta.gamepad;
                }
                ++suizhe_look_frames_;
                free_angles={look.pitch,look.yaw,0};
            }else suizhe_look_={};
            const bool free_look_active=!combat_stock&&!transformed&&input.foreground()&&
                (selected.mode==3||selected.mode==4||selected.mode==5)&&
                (suizhe_first_person?suizhe_manual:wuwa_shoulder_action::control.free_look(anchor.pawn,selected.generation,now,free_angles.data(),
                    input.manual_look(now)?free_mouse_x:0,input.manual_look(now)?free_mouse_y:0,panel_open));
            if(free_look_active){
                const auto view=wuwa_gravity_view::world_angles(free_angles,gravity);
                std::copy(view.begin(),view.end(),input_pose.rotation);
            }
            cache.free_look_active=free_look_active;
            auto& exit=free_look_exit_;
            if(selected.mode!=3||combat_stock||transformed||exit.pawn!=anchor.pawn||
               exit.generation!=selected.generation||now<exit.last_tick||now-exit.last_tick>100)exit={};
            if(free_look_active)exit.start=0;
            else if(exit.was_active){exit.start=now;exit.was_active=false;}
            const bool free_look_return=exit.start&&now-exit.start<420;
            if(free_look_return){
                const float blend=wuwa_shoulder_action::smooth(static_cast<float>(now-exit.start)/420.0f);
                const auto local=wuwa_head_rotation::angles(wuwa_head_rotation::blend(
                    wuwa_head_rotation::quaternion(exit.rotation),
                    wuwa_head_rotation::quaternion(wuwa_gravity_view::local_angles(original.pose,gravity)),blend));
                const auto rotation=wuwa_gravity_view::world_angles(local,gravity);
                std::copy(rotation.begin(),rotation.end(),input_pose.rotation);
            }
            const bool custom_look=free_look_active||free_look_return;
#endif
            auto solver_anchor=anchor;
#ifdef WUWA_WORLD_COLLISION
            std::optional<wuwa_collision::Vec> shoulder_origin;
            wuwa_water_view::Pose water_pose{};
#endif
            bool swim_head_guard=false;
            std::optional<float> swim_surface_floor;
            uintptr_t swim_surface_actor{};
            std::optional<wuwa_eye::Vec> swim_collision_origin;
            bool climbing=false;
#ifdef WUWA_SETTINGS_PANEL
            wuwa_eye::Vec full_rotation{};
#endif
#ifdef WUWA_WORLD_COLLISION
            const auto movement=(selected.mode==3||selected.mode==4||selected.mode==5)?action_state_source.read(anchor,base,now,form_view.mecha):wuwa_action_state::State{};
#ifdef WUWA_SETTINGS_PANEL
            if(movement.valid)native_move=movement.mode;
            if(selected.mode>=3&&selected.mode<=5){
                const bool pending=!movement.valid&&(std::strcmp(movement.reason,"ACTION_MOVEMENT_COMPONENT_UNAVAILABLE")==0||
                    std::strcmp(movement.reason,"ACTION_COMPONENT_OR_MODE_CHANGED_DURING_READ")==0);
                const int status=pending?1:movement.valid&&movement.custom_verified?2:0;
                wuwa_settings::diagnostics.set_action(status,movement.valid&&!movement.custom_verified?
                    "CUSTOM_ENUM_UNVERIFIED":movement.reason,settings.action_compensation,settings.attack_compensation,settings.shoulder_action_camera);
            }
#endif
            cache.diving=movement.kind==wuwa_action_anchor::Kind::dive;
            cache.dive_pitch=0;cache.water_framed=false;
            swim_head_guard=movement.kind==wuwa_action_anchor::Kind::swim||(selected.mode==3&&cache.diving);
            if(!swim_head_guard||selected.mode!=3)water_framing_.reset();
            climbing=movement.kind==wuwa_action_anchor::Kind::climb;
            wuwa_follow_trace::Entry follow_frame;
            follow_frame.tick=now;follow_frame.actor=anchor.pawn;follow_frame.root=anchor.pivot;follow_frame.generation=selected.generation;
#endif
#ifdef WUWA_SETTINGS_PANEL
            wuwa_shoulder_zoom::control.set_base_fov(original.fov);
            const float shoulder_fov=settings.shoulder_fov?static_cast<float>(settings.shoulder_fov):original.fov;
            float shoulder_side_sign=settings.shoulder_right?1.0f:-1.0f;
            float shoulder_orbit_yaw_deg=0.0f;
            wuwa_shoulder_action::View action_camera;
            wuwa_mecha::Effect mech_effect{};
            if(form_view.mecha){
                const auto fp=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
                const auto sh=wuwa_shoulder_action::control.mecha_input(anchor.pawn,anchor.controller,now);
                const bool first=selected.mode==3&&fp.status==1;
                const int move=first?fp.move:sh.move;
                const int mech_move=move?move:movement.mech_flight()?40:movement.mech_hover()?39:0;
                const wuwa_mecha::Motion motion{mech_move,first?fp.dynamic_flags:sh.dynamic_flags,
                    first?fp.skill!=0:(sh.flags&5)!=0,wuwa_shoulder_action::force_native_camera(sh)};
                const auto angles=wuwa_gravity_view::local_angles(original.pose,gravity);
                mecha_first_frames_+=selected.mode==3;
                mecha_shoulder_frames_+=selected.mode==4||selected.mode==5;
                mecha_motion_frames_+=motion.move!=0;
                mecha_stunt_frames_+=(motion.flags&wuwa_mecha::stunt)!=0;
                mecha_seen_flags_|=motion.flags;
                mecha_last_move_=motion.move;
                const auto view_right=wuwa_head_rotation::rotate(wuwa_head_rotation::quaternion(
                    wuwa_gravity_view::world_angles({0.f,angles[1],0.f},gravity)),{0,1,0});
                mech_effect=mecha_camera_.update(anchor.pawn,selected.generation,now,anchor.pivot,gravity.up,view_right,
                    motion,settings.mecha_camera?settings.mecha_intensity:0);
            }else mecha_camera_={};
            gravity_first_frames+=gravity.active&&selected.mode==3;gravity_shoulder_frames+=gravity.active&&(selected.mode==4||selected.mode==5);
            if(previous_gravity!=gravity.active){
                head_source.reset_position_filter();sway.reset();swim_sway.reset();swim_eye.reset();
                observer_eye.reset();torso_eye.reset();character_look.reset();face_look.reset();full_look.reset();body_follow.cancel();
                head_position.reset();ground_recovery_.reset();action_anchor.reset();actor_heading_ready=false;
                previous_gravity=gravity.active;
            }
            if(selected.mode==4||selected.mode==5){
                // Buffered stock-camera offsets must not feed back into the shoulder pivot.
                const float height=anchor.base_eye_readable?anchor.base_eye_height:
                    (gravity.active?wuwa_gravity_view::pivot_height(original.pose,anchor.pivot,gravity):
                     wuwa_shoulder_view::pivot_height(original.pose.location,original.pose.rotation,anchor.pivot.data()));
                active_profile=shoulder_profile(settings.shoulder_height_tenths_cm,height);active_profile.distance=wuwa_shoulder_zoom::control.distance();
                if(form_view.suizhe){
                    // Map the existing zoom controls to the blueprint's 1150 cm minimum and 1300 cm default.
                    active_profile.distance=1150.0f+(active_profile.distance-70.0f)*(150.0f/380.0f);
                }
                active_profile.lateral=wuwa_shoulder_view::lateral(active_profile.distance,shoulder_fov,static_cast<float>(settings.shoulder_lateral_cm),settings.shoulder_center);
                float collision_height=active_profile.height;
                if(!transformed||settings.shoulder_action_camera){
                    RECT viewport{};const float aspect=input.window&&GetClientRect(input.window,&viewport)&&viewport.bottom>viewport.top?
                        static_cast<float>(viewport.right-viewport.left)/static_cast<float>(viewport.bottom-viewport.top):16.0f/9;
                    wuwa_shoulder_action::control.publish(shoulder_scope(anchor,selected.generation,now));
                    bool use_actor_bounds=!transformed;
#if defined(WUWA_ANIMATED_HEAD_PROBE) && defined(WUWA_SELF_CLEARANCE)
                    const auto shape=wuwa_shoulder_action::shape(form_view,pending_render_identity_.asset_family);
                    use_actor_bounds=shape==wuwa_shoulder_action::Shape::normal;
#endif
                    action_camera=wuwa_shoulder_action::control.view(anchor.pawn,selected.generation,now,anchor.pivot,gravity.up,
                        active_profile.distance,active_profile.height,combat.valid&&combat.active,
                        wuwa_gravity_view::local_angles(free_look_active?input_pose:original.pose,gravity),shoulder_fov,aspect,settings.shoulder_right,settings.shoulder_center,static_cast<float>(settings.shoulder_lateral_cm),use_actor_bounds);
                    cache.native_shoulder=action_camera.native_owned;
                    if(form_view.mecha&&!cache.native_shoulder){
                        // Use the standard tracking and battle composition, with the player's close zoom as baseline.
                        const float extra=std::clamp(action_camera.distance-active_profile.distance,-12.f,16.f);
                        action_camera.distance=std::max(70.f,active_profile.distance+extra+mech_effect.retreat);
                        action_camera.height+=mech_effect.lift;
                        action_camera.fov+=mech_effect.fov;
                        action_camera.roll=mech_effect.roll;
                        action_camera.roll_limit=wuwa_mecha::bank_limit;
                        if(!action_camera.active){action_camera.pivot=anchor.pivot;action_camera.active=true;}
                    }
#if defined(WUWA_ANIMATED_HEAD_PROBE) && defined(WUWA_SELF_CLEARANCE)
                    if(settings.shoulder_action_camera&&!cache.native_shoulder&&!action_camera.vehicle&&!form_view.suizhe&&!form_view.mecha&&
                       pending_render_identity_.mesh&&(action_camera.active||!use_actor_bounds)){
                        const float fov=std::clamp(shoulder_fov+action_camera.fov*action_camera.weight,50.f,120.f);
                        const float tan_y=std::tan(fov*.00872664626f)/std::clamp(aspect,1.f,3.f);
                        collision_height+=shoulder_composition_.apply(action_camera,anchor,base,pending_render_identity_,
                            shape,gravity.up,height,tan_y);
                    }
#endif
                    cache.shoulder_dynamic=action_camera.active;cache.shoulder_battle=combat.valid&&combat.active;cache.shoulder_vehicle=action_camera.vehicle;
                    cache.shoulder_requested_distance=action_camera.distance;cache.shoulder_requested_fov=std::clamp(shoulder_fov+action_camera.fov*action_camera.weight,50.0f,120.0f);cache.shoulder_pivot=action_camera.pivot;
#ifdef WUWA_WORLD_COLLISION
                    collision_backend.frame_ignore=action_camera.ignore_actor;
#endif
                    active_profile.distance=action_camera.distance;active_profile.height=action_camera.height;active_profile.lateral=action_camera.lateral;
                }
                if(settings.shoulder_center)active_profile.lateral=0;
#ifdef WUWA_WORLD_COLLISION
                cache.shoulder_swimming=swim_head_guard&&!transformed&&!cache.native_shoulder;
                if(action_camera.active&&action_camera.vehicle_rig){
                    // Keep collision origin anchored at the game's verified native vehicle camera (prevents self-collision bounces).
                    shoulder_origin.reset();
                }else{
                    shoulder_origin=anchor.pivot;
                    if(action_camera.active)shoulder_origin=action_camera.pivot;
                    const float origin_height=cache.shoulder_swimming?35.0f:
                        (action_camera.active&&action_camera.vehicle?action_camera.height:collision_height);
                    for(size_t i=0;i<3;++i)(*shoulder_origin)[i]+=gravity.up[i]*origin_height;
                }
#ifdef WUWA_ANIMATED_HEAD_PROBE
                if(cache.shoulder_swimming&&!gravity.active&&pending_render_identity_.mesh){
                    swim_surface_floor=wuwa_swim_surface::state.floor(anchor.pawn,anchor.controller,pending_render_identity_.mesh,pending_render_identity_.asset,
                        selected.generation,GetTickCount64(),anchor.pivot[2],&swim_surface_actor);
                    if(swim_surface_floor)(*shoulder_origin)[2]=std::max((*shoulder_origin)[2],*swim_surface_floor);
                }
#endif
                if(settings.shoulder_action_camera&&!cache.native_shoulder&&!form_view.suizhe&&shoulder_origin){
                    collision_backend.base=base;collision_backend.pawn=anchor.pawn;collision_backend.owner_thread=input.owner_thread.load();
                    wuwa_shoulder_env::Input env_in{};
                    env_in.now=now;env_in.actor=anchor.pawn;env_in.generation=selected.generation;
                    env_in.origin=*shoulder_origin;env_in.up=gravity.up;
                    const auto env_angles=wuwa_gravity_view::local_angles(free_look_active?input_pose:original.pose,gravity);
                    env_in.yaw_deg=env_angles[1];
                    env_in.base_distance_cm=active_profile.distance;
                    env_in.lateral_setting=static_cast<float>(settings.shoulder_lateral_cm);
                    env_in.lateral_cm=active_profile.lateral;
                    env_in.open_travel=action_camera.open_travel;
                    env_in.prefer_right=settings.shoulder_right;
                    env_in.centered=settings.shoulder_center;
                    env_in.enabled=true;
                    env_in.suppress_enclosure=(combat.valid&&combat.active)||action_camera.vehicle||action_camera.glide||cache.shoulder_swimming||climbing;
                    env_in.suppress_swap=action_camera.vehicle||cache.shoulder_swimming||settings.shoulder_center;
                    env_in.ignore_actor=action_camera.active?action_camera.ignore_actor:0;
                    const auto env_out=shoulder_env.update(env_in,&wuwa_native_collision::Backend::query,&collision_backend);
                    const float env_target_sign=env_in.centered?0.0f:((env_in.prefer_right!=env_out.wall_swapped)?1.0f:-1.0f);
                    float focus_dist=240.0f;
                    if(action_camera.target_actor){
                        const auto target=wuwa_gravity_view::local(action_camera.sight_target,anchor.pivot,gravity);
                        focus_dist=std::hypot(target[0],target[1]);
                    }
                    const auto arc=wuwa_shoulder_env::SideArcSmoother::arc_offsets(env_out.side_sign,env_target_sign,
                        shoulder_env.side_velocity(),env_in.lateral_cm,focus_dist);
                    side_arc.sync(env_out.side_sign,now,anchor.pawn,selected.generation);
                    active_profile.distance=std::max(70.0f,active_profile.distance*env_out.distance_scale)+arc.retreat_cm;
                    active_profile.lateral*=env_out.lateral_scale*env_out.distance_scale;
                    active_profile.height+=env_out.height_offset_cm+arc.lift_cm;
                    shoulder_side_sign=env_out.side_sign;
                    shoulder_orbit_yaw_deg=arc.orbit_yaw_deg;
                }else{
                    shoulder_env.reset(settings.shoulder_right,settings.shoulder_center);
                    const float target_sign=settings.shoulder_center?0.0f:(settings.shoulder_right?1.0f:-1.0f);
                    float focus_dist=240.0f;
                    if(action_camera.target_actor){
                        const float dx=action_camera.sight_target[0]-anchor.pivot[0],dy=action_camera.sight_target[1]-anchor.pivot[1];
                        focus_dist=std::hypot(dx,dy);
                    }
                    const auto arc=side_arc.update(target_sign,now,anchor.pawn,selected.generation,
                        active_profile.lateral,transformed||cache.native_shoulder||form_view.suizhe,focus_dist);
                    active_profile.distance+=arc.retreat_cm;
                    active_profile.height+=arc.lift_cm;
                    shoulder_side_sign=arc.side_sign;
                    shoulder_orbit_yaw_deg=arc.orbit_yaw_deg;
                }
#endif
            }else{
#ifdef WUWA_WORLD_COLLISION
                shoulder_env.reset(settings.shoulder_right,settings.shoulder_center);
                side_arc.reset(settings.shoulder_center?0.0f:(settings.shoulder_right?1.0f:-1.0f));
#endif
            }
            cache.transition_rotation=cache.transition_return=cache.transition_near_head=cache.exit_head_mask=false;
            cache.shoulder_bank_roll=false;
            cache.traversal_roll_limit=0;
            cache.fov_override=selected.mode==3?static_cast<float>(settings.fov):0;
            cache.near_clip_tenths=selected.mode==3?settings.near_clip_tenths:0;
            cache.first_person_custom=selected.mode==3;
            if(selected.mode!=3)wuwa_settings::observer_eye_stabilized=false;
            cache.full_head_rotation=false;
            cache.action_yaw_offset=0;
            cache.gliding=false;
            wuwa_settings::swimming_auto_follow=false;
            wuwa_settings::follow_state=selected.mode==3&&settings.follow_character?
                wuwa_settings::FollowState::waiting:wuwa_settings::FollowState::off;
#endif
#ifdef WUWA_FIRST_PERSON_PROBE
            if(selected.mode==3) {
                active_profile=first_person_profile;
#ifdef WUWA_ANIMATED_HEAD_PROBE
                wuwa_eye::Vec reference{};
                bool follow=false;
#if defined(WUWA_SELF_CLEARANCE)&&defined(WUWA_WORLD_COLLISION)
#ifdef WUWA_ACTION_POSE_TRACE
                if(action_trace_due_){pending_action_trace_.movement_valid=movement.valid;pending_action_trace_.movement_mode=movement.mode;pending_action_trace_.movement_custom=movement.custom;}
#endif
                if(previous_swim_guard!=swim_head_guard){
                    head_source.reset_position_filter();
#ifdef WUWA_SETTINGS_PANEL
                    sway.reset();swim_sway.reset();swim_eye.reset();
#endif
                }
#endif
#ifdef WUWA_SETTINGS_PANEL
                if(previous_climb_correction!=settings.climb_correction){
                    action_anchor.reset();climb_anchor_active=false;joint_solver.reset();sway.reset();
                    character_look.reset();face_look.reset();look_identity={};
                    previous_climb_correction=settings.climb_correction;
                }
                if(previous_full_head_rotation!=settings.full_head_rotation){
                    character_look.reset();face_look.reset();full_look.reset();look_identity={};joint_solver.reset();
                    previous_full_head_rotation=settings.full_head_rotation;
                    full_head_calibrated=false;
                    head_source.recalibrate_view();
                }
                if(previous_head_position!=settings.follow_head_position){head_position.reset();previous_head_position=settings.follow_head_position;}
                follow=settings.follow_character||settings.full_head_rotation||swim_head_guard;
                wuwa_settings::swimming_auto_follow=swim_head_guard;
                wuwa_settings::follow_state=follow?wuwa_settings::FollowState::waiting:wuwa_settings::FollowState::off;
#endif
                bool calibrate_head_view=true;
                bool neutral_head_view=true;
#if defined(WUWA_SETTINGS_PANEL)&&defined(WUWA_BODY_MANAGED_FACING)
                if(settings.full_head_rotation){
                    const auto signals=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
                    // Acquire during ordinary ground locomotion; standing is required
                    // only to renew neutral, not to enable the selected follow mode.
                    const bool ground_ok=movement.kind==wuwa_action_anchor::Kind::ground;
                    calibrate_head_view=ground_ok&&(signals.status!=1||
                        (!signals.performance&&!signals.skill&&!signals.state_skill&&signals.position==0&&
                        (signals.move>=1&&signals.move<=7)));
                    neutral_head_view=ground_ok&&signals.status==1&&!signals.performance&&!signals.skill&&!signals.state_skill&&
                        signals.position==0&&signals.move==1&&signals.state_stand==1&&signals.forward==0&&signals.right==0;
                }
#endif
                const bool aerial_mecha=form_view.mecha&&movement.valid&&movement.mode==5;
                mecha_aerial_frames_+=aerial_mecha;
                if(!head_source.sample(anchor,base,now,reference,follow,input_pose.rotation[1],calibrate_head_view,aerial_mecha)) {
                    mecha_aerial_failures_+=aerial_mecha;
#ifdef WUWA_SETTINGS_PANEL
                    wuwa_settings::observer_eye_stabilized=false;
                    body_follow.cancel();
                    full_head_calibrated=false;full_head_identity={};full_look.reset();
                    sway.reset();swim_sway.reset();climb_view.reset();
#endif
#if defined(WUWA_SELF_CLEARANCE)&&defined(WUWA_WORLD_COLLISION)
                    // The source discarded its reference; dependent position history has the same lifetime.
                    action_anchor.reset();climb_anchor_active=false;joint_solver.reset();
#endif
                    // A bad pose drops this frame only. Identity/focus guards own session suspension.
                    ++first_person_blocked;reason=head_source.reason;cache.valid=false;return false;
                }
                if(aerial_mecha)mecha_peak_eye_offset_=std::max(mecha_peak_eye_offset_,wuwa_collision::distance(reference,anchor.pivot));
                auto character_view=head_source.character_view();
#if defined(WUWA_SETTINGS_PANEL)&&defined(WUWA_WORLD_COLLISION)&&defined(WUWA_SELF_CLEARANCE)
                // All first-person controls and animation angles below share the same
                // upright frame. Bone positions and the collision backend stay in world space.
                const auto player_look=wuwa_gravity_view::local_angles(input_pose,gravity);
                if(gravity.active){
                    std::copy(player_look.begin(),player_look.end(),input_pose.rotation);
                    if(character_view.valid){
                        character_view.full_rotation=wuwa_gravity_view::local_angles(character_view.full_rotation,gravity);
                        character_view.body_full_rotation=wuwa_gravity_view::local_angles(character_view.body_full_rotation,gravity);
                        character_view.rotation=character_view.full_rotation;
                        character_view.body_rotation=character_view.body_full_rotation;
                        const auto up=wuwa_head_rotation::rotate(wuwa_head_rotation::quaternion(character_view.body_full_rotation),{0,0,1});
                        character_view.upright_reference=up[2]>0.7f;
                    }
                }
                const std::array<uint64_t,6> full_identity{anchor.pawn,anchor.root,0,
                    head_source.asset_identity(),selected.generation,head_source.view_generation()};
                if(full_head_identity!=full_identity){
                    full_head_identity=full_identity;full_head_calibrated=false;full_look.reset();head_position.reset();actor_heading_ready=false;
                    character_look.reset();face_look.reset();look_identity={};last_air_dodge_tick_=0;
                }
                if(settings.full_head_rotation&&!full_head_calibrated){
                    bool found_chest{},upright_now{};const auto& geometry=head_source.geometry();
                    for(size_t i=0;i<geometry.count;++i)if(std::strcmp(geometry.parts[i].label,"NECK_CHEST")==0){
                        found_chest=true;
                        const auto up=wuwa_self::sub(geometry.parts[i].b,geometry.parts[i].a);const auto length=wuwa_self::length(up);
                        upright_now=length>1&&wuwa_self::dot(up,gravity.up)/length>0.7f;break;
                    }
                    if(!found_chest)upright_now=character_view.upright_reference;
                    if(movement.kind==wuwa_action_anchor::Kind::ground&&character_view.valid&&upright_now&&character_view.upright_reference)
                        full_head_calibrated=true;
                    else{
                        ++full_head_waiting_frames;
                        if(movement.kind==wuwa_action_anchor::Kind::ground&&upright_now&&character_view.valid&&!character_view.upright_reference)
                            head_source.recalibrate_view();
                    }
                }
#endif
#ifdef WUWA_SETTINGS_PANEL
                auto body_reference=character_view.body_rotation,full_body_reference=character_view.body_full_rotation;
                wuwa_head_rotation::Quat position_frame{0,0,0,1};bool position_frame_valid{};
                if(wuwa_client::cn_layout()){
                    const auto heading=wuwa_actor_heading::read(anchor,source_reader_);
                    if(heading.valid){
                        position_frame=heading.world.rotation;position_frame_valid=true;
                        const auto actor_yaw=wuwa_gravity_view::local_angles(heading.rotation,gravity)[1];
                        if(character_view.valid){
                            if(!actor_heading_ready){actor_heading_bias=std::remainder(body_reference[1]-actor_yaw,360.0f);actor_heading_ready=true;}
                            body_reference[1]=std::remainder(actor_yaw+actor_heading_bias,360.0f);
                        }
                        last_actor_yaw=actor_yaw;last_control_yaw=player_look[1];++actor_heading_samples;
#ifdef WUWA_WORLD_COLLISION
                        follow_frame.actor_heading_valid=true;follow_frame.actor_yaw=heading.rotation[1];
#endif
                    }else ++actor_heading_failures;
                }
                if(previous_position_frame_valid!=position_frame_valid){head_position.reset();previous_position_frame_valid=position_frame_valid;}
#endif
#if defined(WUWA_SELF_CLEARANCE)&&defined(WUWA_WORLD_COLLISION)&&defined(WUWA_SETTINGS_PANEL)
                follow_frame.mesh=head_source.mesh_identity();follow_frame.asset=head_source.asset_identity();
                follow_frame.model=head_source.model_name();
                follow_frame.kind=static_cast<unsigned>(movement.kind);follow_frame.enabled=follow;follow_frame.head_valid=character_view.valid;
                follow_frame.head=character_view.rotation;follow_frame.body=body_reference;
                follow_frame.control={input_pose.rotation[0],input_pose.rotation[1],input_pose.rotation[2]};follow_frame.stability=settings.follow_stability;
                follow_frame.reference=reference;
                follow_frame.full_head_waiting=settings.full_head_rotation&&!full_head_calibrated;
#endif
                if(follow&&character_view.valid){
                    // Climbing keeps the reconstructed reference and its chest filter even with follow enabled.
                    if(swim_head_guard)reference=character_view.position;
#ifdef WUWA_SETTINGS_PANEL
                    else if(settings.follow_head_position&&!(settings.climb_correction&&(climbing||climb_anchor_active)))
                        reference=head_position.apply(reference,character_view.position,now,position_frame);
                    const std::array<uint64_t,4> identity{anchor.pawn,0,head_source.asset_identity(),selected.generation};
                    if(identity!=look_identity){character_look.reset();face_look.reset();full_look.reset();look_identity=identity;}
                    if(wuwa_settings::recenter_requests.exchange(0)){character_look.recenter();face_look.reset();full_look.reset();}
                    const wuwa_eye::Vec control{input_pose.rotation[0],input_pose.rotation[1],input_pose.rotation[2]};
                    int stability=settings.follow_stability;
#ifdef WUWA_WORLD_COLLISION
                    if(settings.climb_correction&&(climbing||climb_anchor_active))stability=100;
#endif
                    const bool stable_action=(settings.climb_correction&&(climbing||climb_anchor_active))||swim_head_guard;
                    if(settings.full_head_rotation&&!full_head_calibrated){
                        full_look.reset();face_look.reset();character_look.reset();
                        wuwa_settings::follow_state=wuwa_settings::FollowState::waiting;
                    }else if(settings.full_head_rotation&&full_head_calibrated&&!stable_action){
                        full_rotation=full_look.apply(character_view.full_rotation,full_body_reference,control,
                            now,true,settings.follow_stability,settings.face_motion,neutral_head_view,true);
                        cache.full_head_rotation=true;face_look.reset();character_look.reset();
                        wuwa_settings::follow_drift_degrees.store(static_cast<int>(std::lround(std::abs(full_rotation[2]))));
                    }else{
                    full_look.reset();
                    const auto rotation=stable_action?
                        character_look.apply(character_view.rotation,control,body_reference,now,input.manual_look(now),stability,head_source.sample_delta_ms()):
                        face_look.apply(character_view.rotation,control,body_reference,now,true,stability,settings.face_motion,head_source.sample_delta_ms());
                    if(stable_action)face_look.reset();else character_look.reset();
                    std::copy(rotation.begin(),rotation.end(),input_pose.rotation);
                    const auto offset=stable_action?character_look.offset():face_look.offset();
                    wuwa_settings::follow_drift_degrees.store(static_cast<int>(std::lround(std::hypot(offset[0],offset[1]))));
                    }
                    if(!settings.full_head_rotation||full_head_calibrated)wuwa_settings::follow_state=wuwa_settings::FollowState::active;
#else
                    std::copy(character_view.rotation.begin(),character_view.rotation.end(),input_pose.rotation);
#endif
                }
#ifdef WUWA_SETTINGS_PANEL
                else {
                    character_look.reset();
                    if(settings.full_head_rotation&&full_head_calibrated&&
                        !(settings.climb_correction&&(climbing||climb_anchor_active))&&!swim_head_guard){
                        const wuwa_eye::Vec control{input_pose.rotation[0],input_pose.rotation[1],input_pose.rotation[2]};
                        full_rotation=full_look.apply({},{},control,now,false,settings.follow_stability,settings.face_motion);
                        cache.full_head_rotation=true;face_look.reset();
                    }else if(follow&&!climbing&&!climb_anchor_active&&!swim_head_guard){
                        full_look.reset();
                        const std::array<uint64_t,4> identity{anchor.pawn,0,head_source.asset_identity(),selected.generation};
                        if(identity!=look_identity){face_look.reset();look_identity=identity;}
                        const wuwa_eye::Vec control{input_pose.rotation[0],input_pose.rotation[1],input_pose.rotation[2]};
                        const auto rotation=face_look.apply({},control,{},now,false,settings.follow_stability,settings.face_motion,head_source.sample_delta_ms());
                        std::copy(rotation.begin(),rotation.end(),input_pose.rotation);
                    }else{face_look.reset();full_look.reset();look_identity={};}
                }
#endif
#if defined(WUWA_SELF_CLEARANCE)&&defined(WUWA_WORLD_COLLISION)
                const auto& body=head_source.geometry();
#if defined(WUWA_ACTION_IDLE)||defined(WUWA_SETTINGS_PANEL)
                const auto fp_air_sig=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
                const bool fp_airborne=movement.mode==3||(fp_air_sig.status==1&&(fp_air_sig.position==2||fp_air_sig.position==7));
                const bool fp_gliding=fp_air_sig.status==1&&fp_air_sig.position==2&&(fp_air_sig.move==16||fp_air_sig.move==28||fp_air_sig.move==30);
#endif
#ifdef WUWA_ACTION_IDLE
                const bool air_travel=fp_air_sig.status==1&&fp_air_sig.position==2&&
                    (fp_air_sig.move==8||fp_air_sig.move==20||fp_air_sig.move==23); // Dodge, Swing, Flying
                // The point-pull trace has native Flying (5) + Air (2). A skill
                // flag alone cannot distinguish that traversal from an attack.
                // Clear the prior twist as well, before the one-frame Falling handoff.
                const bool flying_travel=movement.mode==5&&fp_air_sig.position==2&&out_of_combat&&
                    form_view.kind==wuwa_form_mesh::Kind::normal;
                const bool airborne_attack_scope=fp_airborne&&!fp_gliding&&!flying_travel&&
                    (fp_air_sig.position==0||fp_air_sig.position==2||fp_air_sig.position==7)&&fp_air_sig.vehicle_type==0;
                const bool compensation_scope=wuwa_action_idle::enabled.load()&&!custom_look&&
                    (form_view.kind==wuwa_form_mesh::Kind::normal||form_view.kind==wuwa_form_mesh::Kind::mech)&&
                    !settings.full_head_rotation&&
                    movement.valid&&(movement.kind==wuwa_action_anchor::Kind::ground||airborne_attack_scope)&&
                    !climbing&&!climb_anchor_active&&head_source.model_eye_selected();
                if(compensation_scope){
                    const auto& mesh_rot=head_source.mesh_rotation();
                    wuwa_eye::Transform mesh_check;mesh_check.rotation=mesh_rot;
                    action_idle_result_=action_idle_.update({anchor.pawn,anchor.controller,anchor.root,0,body.asset,selected.generation},
                        mesh_rot,body.chest_rotation,wuwa_eye::valid(mesh_check)&&body.valid&&body.chest_rotation_valid,
                        fp_air_sig,input_pose.rotation[1],static_cast<double>(entry)*.001,
                        settings.action_compensation&&!fp_airborne,settings.attack_compensation&&!air_travel,airborne_attack_scope);
                    input_pose.rotation[1]=action_idle_result_.yaw;
                    cache.action_yaw_offset=action_idle_result_.offset;
                }else {action_idle_.reset();action_idle_result_={};}
#endif
#ifdef WUWA_SETTINGS_PANEL
                // Falling/gliding keeps the same eye history through takeoff and landing.
                // Full head rotation locks directly to the zero-lag live eye bone (raw_world) so rapid attacks never translate across the neck cut plane.
                if(settings.full_head_rotation&&head_source.model_eye_selected()&&!swim_head_guard&&!climbing&&!climb_anchor_active){
                    reference=head_source.raw_world();
                }
                cache.gliding=fp_gliding&&!custom_look&&!transformed&&!settings.full_head_rotation&&out_of_combat;
                air_view=movement.kind==wuwa_action_anchor::Kind::other&&form_view.kind==wuwa_form_mesh::Kind::normal&&
                    (fp_airborne||movement.mode==5)&&fp_air_sig.vehicle_type==0&&
                    (fp_air_sig.position==0||fp_air_sig.position==2||fp_air_sig.position==7)&&
                    !custom_look&&!transformed&&!settings.full_head_rotation&&out_of_combat&&
                    settings.hide_head&&!settings.eye_custom_offset&&head_source.model_eye_selected()&&head_source.framing_masked();
                if(air_view&&fp_air_sig.status==1)air_move=fp_air_sig.move;
                if(head_source.model_eye_selected()&&!settings.full_head_rotation&&movement.valid&&
                   (movement.kind==wuwa_action_anchor::Kind::ground||fp_airborne||form_view.kind==wuwa_form_mesh::Kind::mech)&&
                   !swim_head_guard&&!climbing&&!climb_anchor_active&&form_view.kind!=wuwa_form_mesh::Kind::fox){
                    const auto owner=wuwa_observer_eye::Identity{anchor.pawn,anchor.root,body.mesh,body.asset,selected.generation};
                    const auto observer=gravity.active?
                        observer_eye.update(owner,{},wuwa_gravity_view::local(head_source.center_world(),anchor.pivot,gravity),
                            wuwa_gravity_view::local(head_source.raw_world(),anchor.pivot,gravity),
                            input_pose.rotation[1],now,head_source.sample_delta_ms(),fp_airborne):
                        observer_eye.update(owner,anchor.pivot,head_source.center_world(),head_source.raw_world(),input_pose.rotation[1],now,head_source.sample_delta_ms(),fp_airborne);
                    // A valid sampled eye can have a degenerate horizontal projection in a reclined pose.
                    if(observer)reference=gravity.active?wuwa_gravity_view::world(*observer,anchor.pivot,gravity):*observer;
                    else ++observer_eye_unrefined_frames;
                }else observer_eye.reset();
                wuwa_settings::observer_eye_stabilized=observer_eye.active();
#endif
                unsigned trace_heads{},trace_hands{},trace_chests{},trace_shoulders{};
                for(size_t i=0;i<body.count;++i){
                    if(std::strcmp(body.parts[i].label,"HEAD")==0){follow_frame.raw_head=body.parts[i].a;++trace_heads;}
                    if(std::strcmp(body.parts[i].label,"HAND")==0&&trace_hands<2)follow_frame.hands[trace_hands++]=body.parts[i].a;
                    if(std::strcmp(body.parts[i].label,"NECK_CHEST")==0){follow_frame.raw_chest=body.parts[i].a;follow_frame.raw_neck=body.parts[i].b;++trace_chests;}
                    if(std::strcmp(body.parts[i].label,"SHOULDER")==0&&trace_shoulders<2)follow_frame.shoulders[trace_shoulders++]=body.parts[i].b;
                }
                follow_frame.raw_head_valid=body.valid&&trace_heads==1;
                follow_frame.hands_valid=body.valid&&trace_hands==2;
                follow_frame.chest_pose_valid=body.valid&&trace_chests==1&&body.chest_rotation_valid;
                follow_frame.chest_quaternion=body.chest_rotation;
                follow_frame.shoulders_valid=body.valid&&trace_shoulders==2;
                follow_frame.mesh_quaternion=head_source.mesh_rotation();
                const wuwa_action_anchor::Identity identity{body.actor,body.mesh,body.asset,selected.generation};
#ifdef WUWA_SETTINGS_PANEL
                reference=climb_view.apply(reference,anchor.pivot,head_source.mesh_rotation(),
                    {anchor.pawn,anchor.root,body.mesh,body.asset,selected.generation},now,climbing);
#endif
                wuwa_action_anchor::Result action{reference};
                // Swimming already chose its head reference. Do not carry an unused chest correction onto land.
                if(swim_head_guard){
                    action_anchor.reset();
#ifdef WUWA_SETTINGS_PANEL
                    // Position does not depend on face-axis calibration succeeding this frame.
                    unsigned heads{};wuwa_eye::Vec current_head{};
                    for(size_t i=0;i<body.count;++i)if(std::strcmp(body.parts[i].label,"HEAD")==0){current_head=body.parts[i].a;++heads;}
                    if(heads==1)reference=current_head;
                    if(head_source.model_eye_selected())reference=head_source.raw_world();
                    reference=swim_eye.apply(reference,anchor.pivot,head_source.mesh_rotation(),
                        {body.actor,body.mesh,body.asset,selected.generation},now,settings.follow_stability);
                    float water_start{};
                    if(trace_chests==1&&trace_shoulders==2&&body.valid&&!gravity.active){
                        const auto framing=water_framing_.sample(body.mesh,selected.generation,now,cache.diving,
                            follow_frame.raw_chest,follow_frame.raw_neck,follow_frame.shoulders[0],follow_frame.shoulders[1]);
                        cache.dive_pitch=framing.pitch;
                        if(settings.hide_head&&head_source.model_eye_selected()&&head_source.framing_masked()&&
                           !custom_look&&follow_frame.actor_heading_valid){
                            water_pose=framing;
                            cache.water_framed=true;
                        }
                    }else water_framing_.reset();
                    if(!cache.diving&&!gravity.active)swim_surface_floor=wuwa_swim_surface::state.floor(anchor.pawn,anchor.controller,body.mesh,body.asset,
                        selected.generation,GetTickCount64(),anchor.pivot[2],&swim_surface_actor,&water_start);
                    if(swim_surface_floor&&std::isfinite(water_start))swim_collision_origin=wuwa_eye::Vec{anchor.pivot[0],anchor.pivot[1],water_start};
                    if(swim_surface_floor)reference[2]=std::max(reference[2],*swim_surface_floor);
                    follow_frame.surface_valid=swim_surface_floor.has_value();follow_frame.surface_floor=swim_surface_floor.value_or(0);
                    action.reference=reference;
                    follow_frame.reference=reference;
#endif
                }
                else
#ifdef WUWA_SETTINGS_PANEL
                if(climbing&&!settings.climb_correction){
                    action_anchor.reset();climb_anchor_active=false;++climb_correction_bypassed_frames;
                }else
#endif
                if(gravity.active){
                    const wuwa_eye::Vec local_root{};
                    action=action_anchor.update(identity,movement.kind,wuwa_gravity_view::local(reference,anchor.pivot,gravity),
                        wuwa_gravity_view::local_geometry(body,anchor.pivot,gravity),now,&local_root,head_source.sample_delta_ms());
                    action.reference=wuwa_gravity_view::world(action.reference,anchor.pivot,gravity);
                }else action=action_anchor.update(identity,movement.kind,reference,body,now,&anchor.pivot,head_source.sample_delta_ms());
                if(swim_head_guard)climb_anchor_active=false;
                else if(climbing)climb_anchor_active=action.used;
                else if(!action.used)climb_anchor_active=false;
                solver_anchor.eye_candidate=action.reference;
                automatic_swim_follow_frames+=swim_head_guard&&follow&&character_view.valid;
                stabilized_climb_frames+=climbing&&action.used;
#ifdef WUWA_SETTINGS_PANEL
                if(!swim_head_guard){
                    const bool fp_vehicle=fp_air_sig.status==1&&(fp_air_sig.position==5||fp_air_sig.vehicle_type==6);
                    if(observer_eye.active()||settings.full_head_rotation||fp_vehicle)sway.reset();
                    else solver_anchor.eye_candidate=sway.apply(solver_anchor.eye_candidate,anchor.pivot,
                        body.actor,body.mesh,body.asset,selected.generation,now,settings.shake,head_source.mesh_rotation());
                }
                action_lowering.reset();attack_preview_last_cm=0;
                // Action anchoring, sway and lowering share the same head-distance budget.
                solver_anchor.eye_candidate=wuwa_settings::bounded_reference(solver_anchor.eye_candidate,reference);
                if(head_source.model_eye_selected()&&!transformed&&wuwa_eye::finite(head_source.raw_world())){
                    const auto lag_signals=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
                    const bool tight_action=swim_head_guard||climbing||climb_anchor_active||
                        (lag_signals.status==1&&(lag_signals.position!=0||lag_signals.skill!=0||lag_signals.state_skill!=0))||
                        (movement.valid&&movement.kind!=wuwa_action_anchor::Kind::ground);
                    const float yaw=input_pose.rotation[1]*0.01745329252f;
                    const auto flat_fwd=wuwa_head_rotation::rotate(gravity.rotation,{std::cos(yaw),std::sin(yaw),0.0f});
                    solver_anchor.eye_candidate=wuwa_body_look::clamp_live_eye_lag(
                        solver_anchor.eye_candidate,head_source.raw_world(),flat_fwd,gravity.up,
                        tight_action?0.0f:0.5f,tight_action?1.0f:3.0f,tight_action?3.5f:5.0f);
                    // Bound tracking lag before applying the intentional water offset.
                    if(cache.water_framed)water_pose.place(solver_anchor.eye_candidate,follow_frame.actor_yaw);
                    if(swim_head_guard&&swim_surface_floor)
                        solver_anchor.eye_candidate[2]=std::max(solver_anchor.eye_candidate[2],*swim_surface_floor);
                }
#endif
#else
                solver_anchor.eye_candidate=reference;
#endif
                const auto dyn_signals=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
                const float fp_effective_fov=settings.fov?static_cast<float>(settings.fov):original.fov;
                fp_dyn_result_=fp_dynamics_.update(!form_view.mecha&&!transformed&&!swim_head_guard&&!climbing&&!climb_anchor_active,
                    anchor.pawn,selected.generation,now,anchor.pivot,input_pose.rotation[0],input_pose.rotation[1],
                    dyn_signals,
                    !settings.full_head_rotation&&!custom_look,
                    head_source.model_eye_selected()&&!custom_look,fp_effective_fov,settings,gravity.rotation);
                if(form_view.mecha){
                    fp_dyn_result_={};
                    fp_dyn_result_.fov_offset=mech_effect.fov;
                    fp_dyn_result_.roll=mech_effect.roll;
                    fp_dyn_result_.roll_limit=wuwa_mecha::bank_limit;
                    fp_dyn_result_.pitch_offset=mech_effect.pitch;
                    fp_dyn_result_.dip_z=mech_effect.lift;
                }
#ifdef WUWA_SIDE_FIXTURE
                if(fixture_fp_dynamics)fp_dyn_result_=*fixture_fp_dynamics;
#endif
                if(!transformed&&std::abs(fp_dyn_result_.fov_offset)>0.001f)
                    cache.fov_override=std::clamp(fp_effective_fov+fp_dyn_result_.fov_offset,50.0f,140.0f);
                const bool fp_adaptive_pose=!settings.eye_custom_offset&&settings.hide_head&&head_source.model_eye_selected()&&!transformed;
                const bool fp_in_motion=climbing||climb_anchor_active||swim_head_guard||fp_gliding||
                    (dyn_signals.status==1&&(dyn_signals.position==2||dyn_signals.position==5||dyn_signals.position==7||
                        dyn_signals.vehicle_type==6||dyn_signals.move==4||dyn_signals.move==6))||
                    fp_dynamics_.speed_xy()>180.0f;
                const auto fp_hair_pose=idle_hair_clearance_.update_pose(now,fp_adaptive_pose,fp_adaptive_pose&&!settings.hide_hair,fp_in_motion);
                // Custom controls own the resting pose. Apply only the measured
                // hair and arm corrections to it, without the preset +10/-5 cm.
                if(movement.valid&&!cache.full_head_rotation&&!custom_look&&!climbing&&!climb_anchor_active&&
                   !swim_head_guard&&!dyn_signals.skill&&!dyn_signals.state_skill&&!dyn_signals.performance&&
                   dyn_signals.vehicle_type==0){
                    if(fp_airborne&&!wuwa_action_signals::air_dodge(dyn_signals))
                        arm_framing_weight=fp_gliding?0.65f:0.8f;
                    else if(movement.kind==wuwa_action_anchor::Kind::ground)
                        arm_framing_weight=std::clamp(fp_dyn_result_.locomotion_pull/1.8f,0.0f,1.0f);
                }
                const float base_eye_vert_cm=settings.eye_custom_offset
                    ?static_cast<float>(settings.eye_vertical_tenths_cm)*0.1f
                    :(settings.eye_height==2?3.5f:(settings.eye_height==0?-2.5f:0.0f));
                float high_eye_w=1.0f;
                if(base_eye_vert_cm>0.0f&&head_source.model_eye_selected()){
                    // ECharPositionState: Ground=0; Air, Ride, RailSlide and the other traversal states are nonzero.
                    const bool special=(dyn_signals.status==1&&dyn_signals.position!=0)||
                        (movement.valid&&movement.kind!=wuwa_action_anchor::Kind::ground);
                    high_eye_w=eye_height_transition_.update(
                        {anchor.pawn,anchor.controller,anchor.root,body.mesh,body.asset,selected.generation},now,special);
                }else eye_height_transition_.reset();
                if(head_source.model_eye_selected()){
                    const float raw_vert=std::clamp((base_eye_vert_cm>0.0f?(base_eye_vert_cm*high_eye_w):base_eye_vert_cm)+fp_hair_pose.motion_drop_cm,-6.0f,3.5f);
                    const float eff_vert=raw_vert<0.0f?(raw_vert*(swim_head_guard?0.4f:1.0f)):raw_vert;
                    // The -5 cm running composition is below the actual eye when prone.
                    traversal_height=air_view?eff_vert-0.75f*fp_hair_pose.motion_drop_cm:eff_vert;
                    if(std::abs(eff_vert)>0.001f){
                        wuwa_eye::Vec up_dir=gravity.up;
                        if(cache.full_head_rotation&&!custom_look){
                            const auto face_frame=wuwa_gravity_view::world_frame(full_look.face_frame(input_pose.rotation[1]),gravity);
                            up_dir=wuwa_head_rotation::rotate(face_frame,{0,0,1});
                        }
                        for(size_t i=0;i<3;++i)solver_anchor.eye_candidate[i]+=up_dir[i]*eff_vert;
                    }
                    if(raw_vert<0.0f&&swim_head_guard&&swim_surface_floor)
                        solver_anchor.eye_candidate[2]=std::max(solver_anchor.eye_candidate[2],*swim_surface_floor);
                }
                if(form_view.mecha){
                    for(size_t i=0;i<3;++i)solver_anchor.eye_candidate[i]+=mech_effect.offset[i];
                }
                if(std::abs(fp_dyn_result_.dip_z)>0.001f){
                    for(size_t i=0;i<3;++i)solver_anchor.eye_candidate[i]+=gravity.up[i]*fp_dyn_result_.dip_z;
                }
                active_profile.up=0; // Head reference, not a claimed eye socket; keep existing horizontal clearance.
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
#ifdef WUWA_SETTINGS_PANEL
                if(custom_look){
                    auto view=player_look;
                    if(settings.hide_head&&!form_view.suizhe){
                        const auto heading=wuwa_actor_heading::read(anchor,source_reader_);
                        if(heading.valid){
                            const auto body_angles=wuwa_gravity_view::local_angles(heading.rotation,gravity);
                            const auto unconstrained=view;
                            view[0]=wuwa_view_angle::pitch(view[0],{});
                            view[1]=wuwa_view_angle::yaw(view[1],body_angles[1],90);
                            const bool limited=view!=unconstrained;
                            // Feed the accepted edge back so continued input cannot wrap across the opposite edge.
                            if(free_look_active&&limited)
                                wuwa_shoulder_action::control.accept_free_look_limit(anchor.pawn,selected.generation,view);
                        }
                    }
                    std::copy(view.begin(),view.end(),input_pose.rotation);
                }
#endif
                const float fp_place_aspect=
#if defined(WUWA_SELF_CLEARANCE)||(defined(WUWA_WORLD_COLLISION)&&defined(WUWA_SETTINGS_PANEL))
                    first_person_aspect();
#else
                    16.0f/9.0f;
#endif
                const float fp_place_fov=
#ifdef WUWA_SETTINGS_PANEL
                    cache.fov_override?cache.fov_override:original.fov;
#else
                    original.fov;
#endif
                const int fp_eye_preset=
#ifdef WUWA_SETTINGS_PANEL
                    settings.eye_height;
#else
                    1;
#endif
                const bool fp_eye_custom=
#ifdef WUWA_SETTINGS_PANEL
                    settings.eye_custom_offset;
#else
                    false;
#endif
                const float fp_eye_custom_fwd=
#ifdef WUWA_SETTINGS_PANEL
                    static_cast<float>(settings.eye_forward_tenths_cm)*0.1f;
#else
                    0.0f;
#endif
                const float fp_eye_custom_vert=
#ifdef WUWA_SETTINGS_PANEL
                    static_cast<float>(settings.eye_vertical_tenths_cm)*0.1f;
#else
                    0.0f;
#endif
                const float fp_high_weight=
#ifdef WUWA_SETTINGS_PANEL
                    ((settings.eye_custom_offset?settings.eye_vertical_tenths_cm>0:settings.eye_height==2)?eye_height_transition_.weight():0.0f);
#else
                    0.0f;
#endif
                const float fp_run_pull=
#ifdef WUWA_SETTINGS_PANEL
                    fp_dyn_result_.locomotion_pull;
#else
                    0.0f;
#endif
                const float fp_idle_hair_fwd=
#ifdef WUWA_SETTINGS_PANEL
                    fp_hair_pose.idle_forward_cm;
#else
                    0.0f;
#endif
                const float fp_motion_drop=
#ifdef WUWA_SETTINGS_PANEL
                    fp_hair_pose.motion_drop_cm;
#else
                    0.0f;
#endif
                auto placement=head_source.model_eye_selected()
                    ?wuwa_body_look::place_model_eye(input_pose.rotation[0],fp_eye_preset,fp_place_fov,fp_place_aspect,fp_run_pull,fp_high_weight,swim_head_guard,fp_eye_custom,fp_eye_custom_fwd,fp_eye_custom_vert,fp_idle_hair_fwd,fp_motion_drop)
                    :wuwa_body_look::place(input_pose.rotation[0]);
#ifdef WUWA_WORLD_COLLISION
                if(placement&&cache.water_framed&&cache.diving)
                    placement->forward=water_pose.forward(placement->forward,fp_eye_custom,fp_eye_custom_fwd);
#endif
                if(placement&&transformed&&form_view.kind==wuwa_form_mesh::Kind::fox)placement->forward=1.5f;
#else
                const auto placement=wuwa_first_person::place(input_pose.rotation[0]);
#endif
                if (!placement) { ++first_person_blocked; reason="FIRST_PERSON_PITCH_INVALID"; return false; }
                active_profile.forward=placement->forward+fp_dyn_result_.look_down_forward;
                if(!gravity.active||custom_look)input_pose.rotation[0]=placement->pitch;
                if(gravity.active)input_pose.rotation[2]=player_look[2];
#ifdef WUWA_SETTINGS_PANEL
                if(!settings.hide_head||!head_source.model_eye_selected()||transformed||custom_look||climbing||swim_head_guard||fp_gliding||
                   (!settings.eye_custom_offset&&!settings.full_head_rotation&&out_of_combat))
                    last_air_dodge_tick_=0;
                else if(wuwa_action_signals::air_dodge(dyn_signals))
                    last_air_dodge_tick_=now;
                active_profile.forward=wuwa_body_look::air_dodge_forward(active_profile.forward,now,last_air_dodge_tick_);
                if(fp_gliding&&(!cache.gliding||settings.eye_custom_offset||!settings.hide_head)&&head_source.model_eye_selected()&&!transformed&&!custom_look){
                    const float fp_side_angle=actor_heading_ready?std::abs(std::remainder(input_pose.rotation[1]-last_actor_yaw,360.0f)):0.0f;
                    const float side_t=std::clamp((fp_side_angle-20.0f)/45.0f,0.0f,1.0f);
                    const float smooth_side=side_t*side_t*(3.0f-2.0f*side_t);
                    const float min_glide_pitch=-75.0f+37.0f*smooth_side; // -75 deg straight ahead -> -38 deg looking sideways
                    if(input_pose.rotation[0]<min_glide_pitch)input_pose.rotation[0]=min_glide_pitch;
                }
#endif
                last_first_person_pitch=input_pose.rotation[0];
                last_first_person_forward=active_profile.forward;
            }
#ifdef WUWA_ANIMATED_HEAD_PROBE
            else {head_source.reset();
#ifdef WUWA_SETTINGS_PANEL
                sway.reset();fp_dynamics_.reset();fp_dyn_result_={};idle_hair_clearance_.reset();view_framing_.reset();last_air_dodge_tick_=0;
                character_look.reset();face_look.reset();full_look.reset();full_head_calibrated=false;look_identity={};
#endif
#ifdef WUWA_WORLD_COLLISION
                action_anchor.reset();
                action_lowering.reset();attack_preview_last_cm=0;
                climb_anchor_active=false;
#endif
            }
#endif
#endif
            auto solve_profile=active_profile;
            int solve_side=settings.shoulder_right?5:4;
            auto solve_pose=input_pose;
#ifdef WUWA_SETTINGS_PANEL
            if(selected.mode==4||selected.mode==5){
                const float signed_lat=shoulder_side_sign*active_profile.lateral;
                solve_profile.lateral=std::abs(signed_lat);
                solve_side=signed_lat>=0.0f?5:4;
                if(action_camera.active&&std::abs(action_camera.orbit_yaw)>0.001f){
                    auto local=wuwa_gravity_view::local_angles(solve_pose,gravity);
                    local[1]=std::remainder(local[1]+action_camera.orbit_yaw*action_camera.weight,360.0f);
                    const auto orbit=wuwa_gravity_view::world_angles(local,gravity);
                    std::copy(orbit.begin(),orbit.end(),solve_pose.rotation);
                }
            }
#endif
            const bool use_vehicle_rig=(selected.mode==4||selected.mode==5)&&!transformed&&!cache.native_shoulder&&action_camera.active&&action_camera.vehicle_rig;
            if(selected.mode==0||use_vehicle_rig){
                cache.solved=original.pose;
                if(use_vehicle_rig&&!gravity.active){
                    // Native vehicle cameras carry tiny non-zero roll noise (e.g. 2.5e-6 deg) that would trip
                    // apply_solver_pose's zero-roll guard whenever action_camera.roll crosses zero.
                    cache.solved.rotation[0]=std::clamp(std::remainder(original.pose.rotation[0],360.0f),-85.0f,85.0f);
                    cache.solved.rotation[1]=std::remainder(original.pose.rotation[1],360.0f);
                    cache.solved.rotation[2]=0.0f;
                }
            }
            else if (!session.solve(selected,solve_profile,solver_anchor,solve_pose,cache.solved,solve_side)) { reason="EXISTING_LUA_SOLVER_FAILED"; fatal.store(true); return false; }
#ifdef WUWA_SETTINGS_PANEL
            if(use_vehicle_rig){
                // Apply smooth racing/flight deltas directly in the native full-vehicle camera basis.
                const float w=action_camera.weight;
                const auto vehicle_axes=wuwa_gravity_view::axes(cache.solved);
                for(size_t i=0;i<3;++i){
                    cache.solved.location[i]=original.pose.location[i]+
                        (-vehicle_axes.forward[i]*action_camera.rig_distance+vehicle_axes.right[i]*action_camera.rig_lateral+gravity.up[i]*action_camera.rig_height)*w;
                }
                std::copy_n(cache.solved.location,3,cache.shoulder_candidate.begin());
            }
            if(gravity.active&&!use_vehicle_rig){
                if(selected.mode==3){
                    auto look_pose=original.pose;
                    const wuwa_eye::Vec composed{input_pose.rotation[0],input_pose.rotation[1],input_pose.rotation[2]};
                    if(composed!=wuwa_gravity_view::local_angles(original.pose,gravity)){
                        const auto world=wuwa_gravity_view::world_angles(composed,gravity);
                        std::copy(world.begin(),world.end(),look_pose.rotation);
                    }
                    wuwa_gravity_view::first_person(cache.solved,look_pose,solver_anchor.eye_candidate,gravity,active_profile.forward);
                }
                else if(selected.mode==4||selected.mode==5)wuwa_gravity_view::shoulder(cache.solved,solve_pose,anchor.pivot,gravity,
                    active_profile.height,active_profile.distance,shoulder_side_sign*active_profile.lateral);
            }
            if(cache.full_head_rotation&&!custom_look){
                const auto world=wuwa_gravity_view::world_angles(full_rotation,gravity);
                std::copy(world.begin(),world.end(),cache.solved.rotation);
                const auto face_frame=wuwa_gravity_view::world_frame(full_look.face_frame(input_pose.rotation[1]),gravity);
                full_camera.place({anchor.pawn,anchor.root,head_source.mesh_identity(),head_source.asset_identity(),selected.generation},
                    cache.solved,solver_anchor.eye_candidate,active_profile.forward,now,&face_frame);
            }else full_camera.reset();
            std::array<float,3> base_shoulder_location{};
            bool has_base_shoulder{};
            if(selected.mode==4||selected.mode==5){
                std::copy_n(cache.solved.location,3,base_shoulder_location.begin());
                has_base_shoulder=true;
            }
            if((selected.mode==4||selected.mode==5)&&action_camera.active&&!use_vehicle_rig){
                for(size_t i=0;i<3;++i)cache.solved.location[i]+=action_camera.offset[i];
                for(size_t i=0;i<3;++i)cache.solved.location[i]=original.pose.location[i]+(cache.solved.location[i]-original.pose.location[i])*action_camera.weight;
                if(!transformed&&!cache.native_shoulder&&action_camera.takeoff_shot_weight>0.001f){
                    wuwa_eye::Vec live_head{
                        anchor.pivot[0]+gravity.up[0]*(anchor.base_eye_readable?anchor.base_eye_height:145.0f),
                        anchor.pivot[1]+gravity.up[1]*(anchor.base_eye_readable?anchor.base_eye_height:145.0f),
                        anchor.pivot[2]+gravity.up[2]*(anchor.base_eye_readable?anchor.base_eye_height:145.0f)
                    };
#ifdef WUWA_ANIMATED_HEAD_PROBE
                    wuwa_eye::Vec sampled_head=solver_anchor.eye_candidate;
                    if(head_source.sample(anchor,base,now,sampled_head,false,original.pose.rotation[1]))live_head=sampled_head;
#endif
                    const float w=std::clamp(action_camera.takeoff_shot_weight*action_camera.weight,0.0f,1.0f);
                    const float strength=wuwa_traversal_camera::scale(settings.soaring_intensity);
                    const float shot_dist=std::clamp(132.0f-18.0f*(strength-1.0f),108.0f,148.0f);
                    wuwa_gravity_view::takeoff(cache.solved,live_head,gravity,shot_dist,shoulder_side_sign*22.0f,w);
                }
                std::copy_n(cache.solved.location,3,cache.shoulder_candidate.begin());
            }
            if((selected.mode==4||selected.mode==5)&&std::abs(shoulder_orbit_yaw_deg)>0.001f){
                if(gravity.active){
                    const auto inv=wuwa_head_rotation::inverse(gravity.rotation);
                    auto local_rot=wuwa_head_rotation::angles(wuwa_head_rotation::multiply(inv,wuwa_head_rotation::quaternion({cache.solved.rotation[0],cache.solved.rotation[1],cache.solved.rotation[2]})));
                    local_rot[1]=wuwa_view_angle::wrap(local_rot[1]+shoulder_orbit_yaw_deg);
                    const auto world_rot=wuwa_head_rotation::angles(wuwa_head_rotation::multiply(gravity.rotation,wuwa_head_rotation::quaternion(local_rot)));
                    std::copy(world_rot.begin(),world_rot.end(),cache.solved.rotation);
                }else{
                    cache.solved.rotation[1]=wuwa_view_angle::wrap(cache.solved.rotation[1]+shoulder_orbit_yaw_deg);
                }
            }
#endif
#ifdef WUWA_BODY_MANAGED_FACING
            // Input is guarded before animation. Do not clip a composed full pose
            // back into the ordinary pitch/yaw cone or break its quaternion basis.
            if(cache.near_eye_frame()&&!cache.transition_rotation&&!cache.full_head_rotation)wuwa_view_guard::guard.render(cache.solved.rotation,
                gravity.active?&gravity.rotation:nullptr,cache.action_yaw_offset);
#endif
#ifdef WUWA_SETTINGS_PANEL
            if(swim_head_guard&&swim_surface_floor)cache.solved.location[2]=std::max(cache.solved.location[2],*swim_surface_floor);
            // Check the same view that will reach the renderer after breathing, stride and traversal effects.
            const bool ordinary_view=selected.mode==3&&cache.first_person_custom&&!transformed&&!cache.full_head_rotation&&
                !custom_look&&out_of_combat&&movement.valid&&form_view.kind==wuwa_form_mesh::Kind::normal;
            const bool ground_pose=(movement.kind==wuwa_action_anchor::Kind::ground||(form_view.mecha&&movement.mech_hover()))&&!climb_anchor_active;
            const bool body_view=ordinary_view&&ground_pose;
            const bool adaptive_view=ordinary_view&&settings.hide_head&&!settings.eye_custom_offset&&
                head_source.model_eye_selected()&&head_source.framing_masked();
            const float ground_weight=view_framing_.ground_weight(now,ground_pose,adaptive_view);
            const float fixed_weight=view_framing_.fixed_weight(now,climbing,air_view,cache.gliding,adaptive_view&&!swim_head_guard);
            float look_down_weight{};
            if(body_view||adaptive_view){
                auto angles=wuwa_gravity_view::local_angles(cache.solved,gravity);
                look_down_weight=wuwa_fp_framing::blend_range(-angles[0],20.0f,63.0f);
                if(ground_weight>0&&angles[0]<-42.0f){
                    angles[0]=std::lerp(angles[0],wuwa_fp_framing::body_pitch(angles[0]),ground_weight);
                    const auto world=wuwa_gravity_view::world_angles(angles,gravity);
                    std::copy(world.begin(),world.end(),cache.solved.rotation);
                }
            }
            if(selected.mode==3&&cache.first_person_custom&&!transformed&&!cache.full_head_rotation&&
               (std::abs(fp_dyn_result_.pitch_offset)>0.001f||std::abs(fp_dyn_result_.roll)>0.001f||
                std::abs(mech_effect.yaw)>0.001f)){
                auto angles=wuwa_gravity_view::local_angles(cache.solved,gravity);
                if(form_view.mecha)angles[1]=std::remainder(angles[1]+mech_effect.yaw,360.f);
                if(std::abs(fp_dyn_result_.pitch_offset)>0.001f)
                    angles[0]=std::clamp(angles[0]+fp_dyn_result_.pitch_offset,-85.0f,84.0f);
                if(std::abs(fp_dyn_result_.roll)>0.001f){
                    cache.traversal_roll_limit=fp_dyn_result_.roll_limit;
                    angles[2]+=std::clamp(fp_dyn_result_.roll,-cache.traversal_roll_limit,cache.traversal_roll_limit);
                    cache.shoulder_bank_roll=true;
                }
                const auto world=wuwa_gravity_view::world_angles(angles,gravity);
                std::copy(world.begin(),world.end(),cache.solved.rotation);
            }

#endif
#if defined(WUWA_SETTINGS_PANEL)&&defined(WUWA_SELF_CLEARANCE)&&defined(WUWA_WORLD_COLLISION)&&defined(WUWA_ANIMATED_HEAD_PROBE)
            if(selected.mode==3&&!cache.full_head_rotation&&observer_eye.active()&&form_view.kind==wuwa_form_mesh::Kind::normal){
#ifdef WUWA_ACTION_POSE_TRACE
                if(action_trace_due_){std::copy_n(cache.solved.location,3,pending_action_trace_.eyes[6].begin());pending_action_trace_.eye_valid[6]=true;}
#endif
                const auto& geometry=head_source.geometry();
                const wuwa_eye::Vec eye{cache.solved.location[0],cache.solved.location[1],cache.solved.location[2]};
                const auto owner=wuwa_torso_eye::Identity{anchor.pawn,anchor.root,geometry.mesh,geometry.asset,selected.generation};
                const auto angles=wuwa_gravity_view::local_angles(cache.solved,gravity);
                const auto alignment=gravity.active?torso_eye.apply(owner,{},
                    wuwa_head_rotation::multiply(wuwa_head_rotation::inverse(gravity.rotation),head_source.mesh_rotation()),
                    wuwa_gravity_view::local_geometry(geometry,anchor.pivot,gravity),wuwa_gravity_view::local(eye,anchor.pivot,gravity),
                    angles[0],angles[1],now,head_source.sample_delta_ms()):
                    torso_eye.apply(owner,anchor.pivot,head_source.mesh_rotation(),geometry,eye,cache.solved.rotation[0],cache.solved.rotation[1],now,head_source.sample_delta_ms());
                if(alignment.valid){
                    const auto aligned=gravity.active?wuwa_gravity_view::world(alignment.position,anchor.pivot,gravity):alignment.position;
                    std::copy(aligned.begin(),aligned.end(),cache.solved.location);
                    follow_frame.torso_valid=true;follow_frame.torso_center=gravity.active?wuwa_gravity_view::world(alignment.chest,anchor.pivot,gravity):alignment.chest;
                    follow_frame.torso_shift=alignment.shift;follow_frame.torso_before=alignment.before;follow_frame.torso_weight=alignment.weight;
                }
#ifdef WUWA_ACTION_POSE_TRACE
                if(action_trace_due_){std::copy_n(cache.solved.location,3,pending_action_trace_.eyes[7].begin());pending_action_trace_.eye_valid[7]=true;}
#endif
            }else torso_eye.reset();
            if(selected.mode==3){
                auto geometry=head_source.geometry();geometry.head_masked=head_source.framing_masked();
                // Keep ground framing steady across character-swap keys (1/2/3/4) and action keys
                // instead of releasing for 650 ms and pulling backward afterward; body clearance and
                // the live-eye anti-lag guard already protect every pose continuously.
                const bool ordinary_input=true;
                ground_framing_input_=true;
                const bool on_ground=follow_frame.kind==static_cast<unsigned>(wuwa_action_anchor::Kind::ground);
                const bool framing_scope=(on_ground||movement.mode==3)&&observer_eye.active()&&settings.hide_head&&
                    head_source.model_eye_selected()&&!transformed&&!cache.full_head_rotation&&
                    geometry.valid;
                const bool recovery_scope=on_ground&&observer_eye.active()&&settings.hide_head&&
                    head_source.model_eye_selected()&&!transformed&&!cache.full_head_rotation&&
                    geometry.valid;
                const wuwa_ground_framing::Identity owner{anchor.pawn,anchor.root,geometry.mesh,geometry.asset,selected.generation};
                wuwa_self::View framing_view;std::copy_n(cache.solved.location,3,framing_view.position.begin());
                framing_view.pitch=cache.solved.rotation[0];framing_view.yaw=cache.solved.rotation[1];framing_view.fov=cache.fov_override?cache.fov_override:original.fov;
                auto framing_root=anchor.pivot;auto framing_rotation=head_source.mesh_rotation();
                if(gravity.active){
                    geometry=wuwa_gravity_view::local_geometry(geometry,anchor.pivot,gravity);
                    framing_view.position=wuwa_gravity_view::local(framing_view.position,anchor.pivot,gravity);
                    const auto angles=wuwa_gravity_view::local_angles(cache.solved,gravity);
                    framing_view.pitch=angles[0];framing_view.yaw=angles[1];framing_root={};
                    framing_rotation=wuwa_head_rotation::multiply(wuwa_head_rotation::inverse(gravity.rotation),framing_rotation);
                }
                const auto framed=ground_framing_.apply(owner,framing_view,geometry,now,framing_scope,ordinary_input&&on_ground,head_source.sample_delta_ms());
#ifdef WUWA_ACTION_POSE_TRACE
                if(action_trace_due_){pending_action_trace_.eyes[8]=gravity.active?wuwa_gravity_view::world(framed,anchor.pivot,gravity):framed;pending_action_trace_.eye_valid[8]=true;}
#endif
                framing_view.position=framed;
                auto recovered=ground_recovery_.apply(owner,framing_view,geometry,framing_root,framing_rotation,now,recovery_scope,head_source.sample_delta_ms());
                if(gravity.active)recovered=wuwa_gravity_view::world(recovered,anchor.pivot,gravity);
                std::copy(recovered.begin(),recovered.end(),cache.solved.location);
#ifdef WUWA_ACTION_POSE_TRACE
                if(action_trace_due_){pending_action_trace_.eyes[9]=recovered;pending_action_trace_.eye_valid[9]=true;}
#endif
            }else {ground_framing_.reset();ground_recovery_.reset();}
#endif
#ifdef WUWA_WORLD_COLLISION
            follow_frame.candidate=solver_anchor.eye_candidate;
#ifdef WUWA_SETTINGS_PANEL
            follow_frame.full_head_active=cache.full_head_rotation;
#endif
            std::copy_n(cache.solved.location,3,follow_frame.nominal.begin());
            std::copy_n(cache.solved.rotation,3,follow_frame.look.begin());
#endif
#ifdef WUWA_SELF_CLEARANCE
            if(selected.mode==3){
                wuwa_self::View nominal;
                nominal.swim_head_guard=swim_head_guard;
#ifdef WUWA_SETTINGS_PANEL
                // The normal 2 cm first-person near plane uses the eye sweep,
                // regardless of head visibility. The shoulder boom stays separate.
                nominal.compact_world=settings.hide_head||(cache.near_clip_tenths>0&&cache.near_clip_tenths<=20);
                compact_climb_world_frames+=climbing&&nominal.compact_world;
                compact_first_person_world_frames+=nominal.compact_world;
#endif
                const bool entering_water=swim_head_guard&&!previous_swim_guard;
                swim_entries+=entering_water;
                swim_entry_samples+=entering_water&&swim_surface_floor.has_value();
                previous_swim_guard=swim_head_guard;
                std::copy_n(cache.solved.location,3,nominal.position.begin());
                nominal.pitch=cache.solved.rotation[0];nominal.yaw=cache.solved.rotation[1];nominal.fov=original.fov;
#ifdef WUWA_SETTINGS_PANEL
                nominal.full_rotation=cache.full_head_rotation||cache.gravity_rotation||cache.shoulder_bank_roll;
                nominal.gravity_up=gravity.up;
                nominal.ground_cut_weight=ground_weight;
                if(climbing&&adaptive_view)nominal.neck_margin=1.0f;
                nominal.roll=cache.solved.rotation[2];
                if(cache.fov_override)nominal.fov=static_cast<float>(cache.fov_override);
#endif
                nominal.aspect=first_person_aspect();
                auto visible_geometry=head_source.geometry();visible_geometry.head_masked=head_source.framing_masked();
                if(visible_geometry.head_masked&&head_source.model_eye_selected()&&!transformed&&wuwa_eye::finite(head_source.raw_world()))
                    nominal.masked_live_eye=head_source.raw_world();
#ifdef WUWA_SETTINGS_PANEL
                if((body_view||adaptive_view)&&visible_geometry.valid&&visible_geometry.count>=2&&
                   (nominal.masked_live_eye||!settings.hide_head)&&
                   std::strcmp(visible_geometry.parts[0].label,"HEAD")==0&&
                   std::strcmp(visible_geometry.parts[1].label,"NECK_CHEST")==0){
                    auto position=nominal.position;
                    if(ground_weight<1&&look_down_weight>0)
                        position=wuwa_fp_framing::traversal_pivot(nominal,visible_geometry,look_down_weight);
                    if(ground_weight>0){
                        std::optional<float> forward;
                        if(settings.eye_custom_offset)forward=settings.eye_forward_tenths_cm*0.1f;
                        const auto ground=wuwa_fp_framing::body_pivot(nominal,visible_geometry,gravity.forward,look_down_weight,forward,
                            active_profile.forward-ground_framing_.pull());
                        for(size_t i=0;i<3;++i)position[i]=std::lerp(position[i],ground[i],ground_weight);
                    }
                    nominal.position=position;
                    follow_frame.nominal=nominal.position;
                }
                if(nominal.masked_live_eye&&visible_geometry.valid){
                    const auto axes=wuwa_self::basis(nominal);
                    auto forward=cache.full_head_rotation&&!custom_look?
                        wuwa_head_rotation::rotate(wuwa_gravity_view::world_frame(full_look.face_frame(input_pose.rotation[1]),gravity),{1,0,0}):
                        axes.flat_forward;
                    if(adaptive_view&&ground_weight>0){
                        const float body_share=ground_weight*(1-look_down_weight);
                        for(size_t i=0;i<3;++i)forward[i]=std::lerp(forward[i],gravity.forward[i],body_share);
                    }
                    const float idle_margin=settings.eye_custom_offset?0.0f:idle_hair_clearance_.value();
                    nominal.position=view_framing_.apply(nominal,visible_geometry,now,idle_margin,
                        !settings.hide_hair,arm_framing_weight*(1.0f-look_down_weight),forward,look_down_weight);
                    if(fixed_weight>0&&visible_geometry.count>=2&&std::strcmp(visible_geometry.parts[1].label,"NECK_CHEST")==0){
                        const auto target=view_framing_.stabilize_action(nominal,visible_geometry,anchor.pivot,gravity.forward,
                            head_source.mesh_rotation(),{anchor.pawn,anchor.root,visible_geometry.mesh,visible_geometry.asset,selected.generation},now,traversal_height);
                        for(size_t i=0;i<3;++i)nominal.position[i]=std::lerp(nominal.position[i],target[i],fixed_weight);
                    }
                    if(swim_surface_floor)nominal.position[2]=std::max(nominal.position[2],*swim_surface_floor);
                    follow_frame.nominal=nominal.position;
                }else view_framing_.reset();
                if(form_view.suizhe&&visible_geometry.valid){
                    // Put the camera ahead of the unmasked helmet along the actual rendered look direction.
                    const auto& head=visible_geometry.parts.front();
                    const auto direction=wuwa_self::basis(nominal).forward;
                    const float depth=wuwa_self::dot(wuwa_self::sub(nominal.position,head.a),direction);
                    nominal.position=wuwa_self::add(nominal.position,wuwa_self::mul(direction,std::max(0.0f,head.radius+4.0f-depth)));
                    follow_frame.nominal=nominal.position;
                }
#endif
#ifdef WUWA_DEVELOPER
                const auto& developer_asset=head_source.asset_label();
                wuwa_developer::store.scope(developer_asset.empty()?std::string{}:developer_asset+"/form"+std::to_string(static_cast<int>(form_view.kind)));
                const auto developer_values=wuwa_developer::store.active();
                developer_pending_={};developer_cache_tick_=now;developer_pending_.asset=wuwa_developer::store.scope();developer_pending_.tick=now;
                developer_pending_.actor=anchor.pawn;developer_pending_.mesh=head_source.mesh_identity();developer_pending_.generation=selected.generation;
                developer_pending_.config_revision=wuwa_developer::store.revision();developer_pending_.first_person=true;
                developer_pending_.control={input_pose.rotation[0],input_pose.rotation[1],input_pose.rotation[2]};
                if(!developer_values[wuwa_developer::enabled]||developer_values[wuwa_developer::anchor]!=2||follow_frame.chest_pose_valid){
                    nominal=developer_camera_.apply(nominal,anchor.pivot,head_source.raw_world(),follow_frame.raw_neck,developer_pending_.control,
                        {anchor.pawn,head_source.mesh_identity(),head_source.asset_identity(),selected.generation},now,developer_values,developer_pending_.config_revision);
                    developer_pending_.custom=developer_values[wuwa_developer::enabled]!=0;
                    std::copy(nominal.position.begin(),nominal.position.end(),cache.solved.location);
                    cache.solved.rotation[0]=nominal.pitch;cache.solved.rotation[1]=nominal.yaw;cache.solved.rotation[2]=nominal.roll;
                }else developer_pending_.reason="NECK_ANCHOR_UNAVAILABLE";
                developer_pending_.requested=nominal.position;follow_frame.nominal=nominal.position;
#endif
                const auto joint_entry=timing_us();
                const auto proposal=wuwa_eye_clearance::project(nominal,visible_geometry);
                collision_backend.base=base;collision_backend.pawn=anchor.pawn;collision_backend.owner_thread=input.owner_thread.load();
                std::optional<wuwa_eye::Vec> eye_collision_origin;
#ifdef WUWA_SETTINGS_PANEL
                if((cache.full_head_rotation||(head_source.model_eye_selected()&&head_source.framing_masked()&&!transformed))&&
                   (head_source.native_eye_active()||head_source.framing_masked())&&!swim_head_guard&&wuwa_eye::finite(head_source.raw_world()))
                    eye_collision_origin=head_source.raw_world();
#endif
                // For a displaced cockpit anchor the sweep at the live masked eye. The joint solver
                // still checks world contact, body clearance and the full path to the proposed position.
                const bool displaced=form_view.mecha&&movement.valid&&movement.mode==5&&eye_collision_origin&&
                    wuwa_collision::distance(*eye_collision_origin,anchor.pivot)>600.f&&
                    wuwa_collision::distance(*eye_collision_origin,nominal.position)<24.f;
                const auto& sweep_origin=displaced?*eye_collision_origin:anchor.pivot;
                auto resolved=joint_solver.solve(nominal,visible_geometry,sweep_origin,proposal,selected.generation,now,
                    &wuwa_native_collision::Backend::query,&collision_backend,follow_frame.kind,swim_surface_floor,swim_surface_actor,swim_collision_origin,eye_collision_origin,
                    gravity.rotation);
                auto joint_queries=resolved.queries;
#ifdef WUWA_SETTINGS_PANEL
                if(cache.full_head_rotation&&!custom_look&&full_camera.resolved(resolved.valid))transition.reset(true);
#endif
                const auto joint_group=nominal.pitch<-25.0f?1U:0U;
                joint_work_[joint_group].add(timing_us()-joint_entry);joint_queries_[joint_group]+=joint_queries;
                self_reason=resolved.reason;
                if(resolved.valid){
                    std::copy(resolved.position.begin(),resolved.position.end(),cache.solved.location);
                    last_self_move=wuwa_collision::distance(resolved.position,nominal.position);
                    max_self_move=std::max(max_self_move,last_self_move);
                    self_avoided+=last_self_move>0.01f;
                }else{
                    // Keep the baseline wall-preserving behavior when no joint-valid point exists.
                    cache.solved=original.pose;cache.stock_fallback=true;++self_world_conflicts;
                    climb_stock_fallbacks+=climbing;swim_stock_fallbacks+=swim_head_guard;
                    swim_entry_fallbacks+=entering_water;
#ifdef WUWA_SETTINGS_PANEL
                    cache.fov_override=0;
                    cache.first_person_custom=false;
                    cache.full_head_rotation=false;
                    cache.shoulder_bank_roll=false;
                    cache.traversal_roll_limit=0;
#endif
                    self_fallbacks+=!proposal;
                }
            }else{
            joint_solver.reset();
            bool self_blocked_now=false;
            wuwa_self::View self_view;
            if(selected.mode==3){
                std::copy_n(cache.solved.location,3,self_view.position.begin());
                self_view.pitch=cache.solved.rotation[0];self_view.yaw=cache.solved.rotation[1];self_view.fov=original.fov;
                self_view.aspect=first_person_aspect();
                const auto guarded=self_solver.solve(self_view,head_source.geometry(),selected.generation,now);
                last_self_move=guarded.moved;max_self_move=std::max(max_self_move,guarded.moved);
                if(std::strcmp(guarded.part,"NONE")!=0)last_self_part=guarded.part;
                if(guarded.custom){
                    self_view=guarded.view;std::copy(self_view.position.begin(),self_view.position.end(),cache.solved.location);
                    self_avoided+=guarded.status==wuwa_self::Status::avoided;
                    self_reason=guarded.status==wuwa_self::Status::avoided?"SELF_ENVELOPE_AVOIDED":"SELF_ENVELOPE_CLEAR";
                }else{
                    cache.solved=original.pose;cache.stock_fallback=true;self_blocked_now=true;++self_fallbacks;
                    self_reason=guarded.status==wuwa_self::Status::stock_no_room?"SELF_NO_ROOM_STOCK_POSE":"SELF_GEOMETRY_INVALID_STOCK_POSE";
                }
            }else{self_solver.reset();self_reason="NOT_FIRST_PERSON";}
            if(!self_blocked_now){
#endif
#ifdef WUWA_WORLD_COLLISION
            collision_backend.base=base;collision_backend.pawn=anchor.pawn;collision_backend.owner_thread=input.owner_thread.load();
#ifdef WUWA_SETTINGS_PANEL
            if(cache.native_shoulder||selected.mode==0){
                // The native endpoint is already at stock. Only the interpolated
                // path needs a sweep when returning from a custom camera.
                cache.solved=original.pose;cache.stock_fallback=true;collision_solver.reset();collision_tick=0;
            }
            else
#endif
            {
            wuwa_collision::Request query{};
            if(shoulder_origin)query.stock=*shoulder_origin;
            else std::copy_n(original.pose.location,3,query.stock.begin());
            std::copy_n(cache.solved.location,3,query.target.begin());
            query.actor=anchor.pawn;query.generation=selected.generation;
            if(cache.shoulder_swimming)query.water_actor=swim_surface_actor;
#ifdef WUWA_SETTINGS_PANEL
            if((shoulder_origin||use_vehicle_rig)&&action_camera.active){query.ignore_actor=action_camera.ignore_actor;query.recovery_delay=use_vehicle_rig?.12f:.06f;query.recovery_rate=use_vehicle_rig?3.2f:6.5f;}
            if(shoulder_origin&&form_view.suizhe){
                const float span=wuwa_collision::distance(query.stock,query.target);
                if(span>1999.0f)for(size_t i=0;i<3;++i)query.target[i]=query.stock[i]+(query.target[i]-query.stock[i])*(1999.0f/span);
            }
#endif
            const auto delta=collision_tick && now>=collision_tick && now-collision_tick<=250 ?
                static_cast<float>(now-collision_tick)/1000.0f : 1.0f/60.0f;
            if(!collision_tick||now<collision_tick||now-collision_tick>250)collision_solver.reset();
            collision_tick=now;
            const bool zero_vehicle_delta=use_vehicle_rig&&wuwa_collision::distance(query.stock,query.target)<.5f;
            if(zero_vehicle_delta){
                std::copy_n(original.pose.location,3,cache.solved.location);
            }else{
            const auto resolved=collision_solver.solve(query,delta,&wuwa_native_collision::Backend::query,&collision_backend);
            if(shoulder_origin)shoulder_collision_trace.record(now,cache.solved.rotation[0],anchor.pivot,
                {original.pose.location[0],original.pose.location[1],original.pose.location[2]},query,resolved);
            if(resolved.custom) {
                std::copy(resolved.position.begin(),resolved.position.end(),cache.solved.location);
                collision_retractions+=resolved.fraction<0.999f;
#ifdef WUWA_SETTINGS_PANEL
                if(shoulder_origin&&action_camera.active&&action_camera.target_actor&&action_camera.target_actor!=anchor.pawn){
                    wuwa_collision::Request sight{resolved.position,action_camera.sight_target,2,1,anchor.pawn,selected.generation};
                    sight.ignore_actor=action_camera.ignore_actor;sight.target_actor=action_camera.target_actor;
                    if(wuwa_collision::distance(sight.stock,sight.target)>.1f){
                        const auto visibility=wuwa_native_collision::Backend::query(&collision_backend,sight);
                        if(visibility.valid)wuwa_shoulder_action::control.visibility(anchor.pawn,selected.generation,action_camera.target_actor,!visibility.blocking&&!visibility.initial_overlap,now);
                    }
                }
#endif
            } else if(use_vehicle_rig) {
                // Keep camera safely at the game's verified native vehicle pose without breaking FOV/roll or next-frame publish.
                std::copy_n(original.pose.location,3,cache.solved.location);
            } else if(cache.shoulder_swimming) {
                // Retain look input at the native position when the custom segment is unverified.
                std::copy_n(original.pose.location,3,cache.solved.location);
                if(swim_surface_floor&&cache.solved.location[2]<*swim_surface_floor){
                    auto rise=query;
                    std::copy_n(cache.solved.location,3,rise.stock.begin());
                    rise.target=rise.stock;rise.target[2]=*swim_surface_floor;
                    const auto hit=wuwa_native_collision::Backend::query(&collision_backend,rise);
                    if(hit.valid&&!hit.blocking&&!hit.initial_overlap&&hit.time==1)cache.solved.location[2]=*swim_surface_floor;
                }
            } else if((selected.mode==4||selected.mode==5)&&has_base_shoulder) {
                auto base_query=query;
                std::copy(base_shoulder_location.begin(),base_shoulder_location.end(),base_query.target.begin());
                const auto base_resolved=collision_solver.solve(base_query,delta,&wuwa_native_collision::Backend::query,&collision_backend);
                if(base_resolved.custom){
                    std::copy(base_resolved.position.begin(),base_resolved.position.end(),cache.solved.location);
                    collision_retractions+=base_resolved.fraction<0.999f;
                }else{
                    // Keep selection and input active: a collision is not a focus or identity failure.
                    cache.solved=original.pose;cache.stock_fallback=true;++collision_stock_fallbacks;
                }
            } else {
                // Keep selection and input active: a collision is not a focus or identity failure.
                cache.solved=original.pose;cache.stock_fallback=true;++collision_stock_fallbacks;
            }
#ifdef WUWA_SELF_CLEARANCE
            if(selected.mode==3&&resolved.custom){
                std::copy_n(cache.solved.location,3,self_view.position.begin());
                if(wuwa_self::contact(self_view,head_source.geometry()).depth>0.01f){
                    cache.solved=original.pose;cache.stock_fallback=true;self_solver.reset();++self_world_conflicts;
                    self_reason="WORLD_RETRACTION_ENTERED_SELF_ENVELOPE_STOCK_POSE";
                }
            }
#endif
            }
            }
#endif
#ifdef WUWA_SELF_CLEARANCE
            }
            }
#endif
#ifdef WUWA_WORLD_COLLISION
            if(selected.mode==3){
                std::copy_n(cache.solved.location,3,follow_frame.final.begin());
                std::copy_n(cache.solved.rotation,3,follow_frame.look.begin());
                follow_frame.custom=std::memcmp(&cache.solved,&original.pose,sizeof(cache.solved))!=0;
#ifdef WUWA_SETTINGS_PANEL
                follow_frame.full_head_active=cache.first_person_custom&&cache.full_head_rotation;
#endif
                follow_trace.record(follow_frame);
                pending_idle_={};pending_idle_.frame=follow_frame;
#ifdef WUWA_ANIMATED_HEAD_PROBE
                pending_idle_.clock=head_source.clock_sample();pending_idle_.raw_eye=head_source.raw_world();
                pending_idle_.filtered_eye=head_source.last_world;pending_idle_.delta_ms=head_source.sample_delta_ms();
                pending_idle_.alpha=head_source.filter_alpha();pending_idle_.native_eye=head_source.native_eye_active();
                pending_idle_.requested=wuwa_native_mask::state.requested();
                pending_ground_trace_=follow_frame.kind==static_cast<unsigned>(wuwa_action_anchor::Kind::ground)&&!transformed&&
                    settings.hide_head&&observer_eye.active()&&!cache.full_head_rotation&&!cache.gravity_rotation;
#endif
            }
#endif
            if(selected.mode==3&&cache.first_person_custom&&!cache.stock_fallback&&!transformed){
                if(wuwa_fp_sensory::mailbox.attached&&settings.fp_autofocus_dof_enabled){
                    const auto signals=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
                    const bool calm=out_of_combat&&signals.status==1&&signals.position==0&&
                        signals.move>=1&&signals.move<=3&&!signals.performance&&!signals.skill&&!signals.state_skill&&
                        !climbing&&!swim_head_guard&&!panel_open;
                    sensory_focus_allowed=calm;
                }
            }
            if(selected.mode==4||selected.mode==5){
                const float fov=cache.stock_fallback||cache.native_shoulder||(transformed&&!settings.shoulder_action_camera)||combat_stock?original.fov:
                    (form_view.mecha||settings.shoulder_action_camera)&&action_camera.active?
                    std::clamp(shoulder_fov+action_camera.fov*action_camera.weight,50.0f,120.0f):shoulder_fov;
                cache.fov_override=std::abs(fov-original.fov)>.001f?fov:0;
                if(!cache.stock_fallback&&!cache.native_shoulder&&!transformed&&!combat_stock&&
                   (form_view.mecha||settings.shoulder_action_camera)&&action_camera.active&&std::abs(action_camera.roll)>0.001f){
                    // NativeViewpoint applies an 18.5-degree ceiling to authorized bank roll (supports up to 150% soaring intensity).
                    const float shoulder_roll_limit=std::min(action_camera.roll_limit,18.5f);
                    cache.solved.rotation[2]=std::remainder(cache.solved.rotation[2]+
                        std::clamp(action_camera.roll*action_camera.weight,-shoulder_roll_limit,shoulder_roll_limit),360.0f);
                    cache.shoulder_bank_roll=true;
                    cache.traversal_roll_limit=shoulder_roll_limit;
                }
            }
            if(!cache.native_shoulder&&(selected.mode!=3||cache.first_person_custom)){
                const auto heading=wuwa_gravity_view::world_frame(wuwa_head_rotation::quaternion(
                    {0,wuwa_gravity_view::local_angles(original.pose,gravity)[1],0}),gravity);
                auto blend=transition.propose({player,anchor.pawn,anchor.root},selected.mode,settings.shoulder_right,
                    selected.generation,anchor.pivot,original,cache.solved,cache.fov_override?cache.fov_override:original.fov,
                    transition_now,wuwa_switch_fade::state.cutting()?0:transition_duration(),0,settings.shoulder_center,&heading);
                transition_progress=blend.progress;
                if(blend.blending){
                    auto transition_head=solver_anchor.eye_candidate;
                    bool transition_ok=true;
                    if(selected.mode!=3){
                        if(!head_source.sample(anchor,base,now,transition_head,false,original.pose.rotation[1])){
                            transition.fail_selection();++transition_rejected;reason="TRANSITION_CURRENT_BODY_UNAVAILABLE";return false;
                        }
                    }
                    wuwa_self::View view;std::copy_n(blend.pose.location,3,view.position.begin());
                    view.pitch=blend.pose.rotation[0];view.yaw=blend.pose.rotation[1];view.roll=blend.pose.rotation[2];
                    view.fov=blend.fov;view.full_rotation=true;view.compact_world=true;view.physical_only=true;
                    view.gravity_up=gravity.up;
                    const bool near_masked_head=selected.mode!=3&&blend.from_first&&leaving_eye&&settings.hide_head&&
                        head_source.current_mask_active(now)&&
                        wuwa_collision::distance(view.position,transition_head)<55.0f;
                    auto transition_body=head_source.geometry();
                    if(near_masked_head){
                        transition_body.head_masked=true;
                        if(head_source.model_eye_selected()&&wuwa_collision::distance(view.position,head_source.raw_world())<18.0f){
                            view.physical_only=false;
                            view.masked_live_eye=head_source.raw_world();
                            view.aspect=first_person_aspect();
                        }
                    }
                    std::optional<wuwa_eye::Vec> proposal;
                    auto projected=view;
                    for(int i=0;i<16;++i){
                        const auto hit=wuwa_eye_clearance::contact(projected,transition_body);
                        if(hit.depth<=0.01f){proposal=projected.position;break;}
                        projected.position=wuwa_self::add(projected.position,wuwa_self::mul(hit.normal,hit.depth+0.01f));
                    }
                    collision_backend.base=base;collision_backend.pawn=anchor.pawn;collision_backend.owner_thread=input.owner_thread.load();
                    const auto safe=transition_joint.solve(view,transition_body,anchor.pivot,proposal,
                        selected.generation,transition_now,&wuwa_native_collision::Backend::query,&collision_backend,0,{},0,{},{},gravity.rotation);
                    if(!safe.valid){
                        ++transition_rejected;reason="TRANSITION_BODY_OR_WORLD_BLOCKED";transition_ok=false;
                    }else{
                        const auto previous=transition.previous_point(anchor.pivot);
                        if(wuwa_collision::distance(previous,safe.position)>0.01f){
                            const wuwa_collision::Request path{previous,safe.position,3,1,anchor.pawn,selected.generation};
                            const auto hit=wuwa_native_collision::Backend::query(&collision_backend,path);
                            if(!hit.valid||hit.initial_overlap||hit.blocking||hit.time!=1){
                                ++transition_rejected;reason="TRANSITION_PATH_BLOCKED";transition_ok=false;
                            }
                        }
                    }
                    if(transition_ok){
                        std::copy(safe.position.begin(),safe.position.end(),blend.pose.location);
                        // The validated intermediate frame now owns rendering, even when
                        // its endpoint fell back to the native camera.
                        cache.stock_fallback=false;
                        ++transition_frames;cache.transition_rotation=true;
                        if(combat_blending_)++combat_transition_frames;
                        cache.transition_near_head=(selected.mode==3||blend.from_first)&&
                            wuwa_collision::distance(safe.position,transition_head)<55.0f;
                        if(near_masked_head&&cache.transition_near_head){
                            view.position=safe.position;
                            transition_body.head_masked=false;
                            cache.exit_head_mask=wuwa_eye_clearance::physical_contact(view,transition_body).depth>0.01f;
                        }
                        if(cache.transition_near_head)cache.near_clip_tenths=settings.near_clip_tenths;
                    }else if(!cache.stock_fallback){
                        // Keep the already-validated endpoint instead of resetting progress to t=0 every frame.
                        blend.pose=cache.solved;
                        blend.fov=cache.fov_override?cache.fov_override:original.fov;
                        blend.progress=1.0f;blend.blending=false;
                        transition_progress=1.0f;
                        combat_blending_=false;
                    }else{
                        transition.fail_selection();return false;
                    }
                }
                cache.transition_return=selected.mode==0;
                if(!blend.blending)combat_blending_=false;
                cache.solved=blend.pose;
                cache.fov_override=std::abs(blend.fov-original.fov)>0.001f?blend.fov:0;
            }else transition.reset(selected.mode==3&&cache.stock_fallback);
#if defined(WUWA_SETTINGS_PANEL)&&defined(WUWA_ANIMATED_HEAD_PROBE)&&defined(WUWA_WORLD_COLLISION)
            using namespace wuwa_idle_showcase;
            cinema_now=clock_us();cinema_activity=wuwa_settings::idle_cinema_activity.load();
            const auto epoch=wuwa_settings::idle_cinema_epoch.load();
            if(epoch!=idle_cinema_epoch_||selected.generation!=idle_cinema_generation_){
                idle_cinema_.reset();idle_cinema_epoch_=epoch;idle_cinema_generation_=selected.generation;
            }
            Frame cinema;
            cinema.now=cinema_now;cinema.owner=anchor.pawn;cinema.activity=cinema_activity;
            cinema.look_activity=wuwa_settings::idle_cinema_look_activity.load();
            const bool force_cinema=wuwa_settings::idle_cinema_force_start.load(std::memory_order_relaxed);
            cinema.delay_seconds=force_cinema?0:settings.shoulder_idle_delay_s;
            const bool showing=idle_cinema_.showcasing(cinema.owner,cinema_now);
            cinema.eligible=(selected.mode==4||selected.mode==5)&&settings.enable_shoulder&&(settings.shoulder_idle_cinema||force_cinema)&&
                !panel_open&&input.foreground()&&out_of_combat&&!combat_stock&&!transformed&&!gravity.active&&
                (showing||(!cache.transition_rotation&&!cache.stock_fallback))&&!cache.native_shoulder&&!action_camera.vehicle&&!action_camera.glide&&
                !swim_head_guard&&!climbing;
            const auto signals=cinema.eligible?wuwa_shoulder_action::control.cinema(anchor.pawn,anchor.controller,now):wuwa_shoulder_action::CinemaInput{};
            cinema.eligible=cinema.eligible&&signals.valid&&!signals.hard;
            cinema_hud_wanted=cinema.eligible;
            cinema.active_input=signals.activity||(!showing&&!signals.idle);
            cinema.active_look=signals.look;
            std::copy_n(cache.solved.location,3,cinema.shoulder.position.begin());
            std::copy_n(cache.solved.rotation,3,cinema.shoulder.rotation.begin());
            cinema.shoulder.fov=cache.fov_override?cache.fov_override:original.fov;
            if(cinema.eligible&&idle_cinema_.needs_subject(cinema_now,cinema.delay_seconds)){
                cinema.subject.root=anchor.pivot;
                const bool tracking=idle_cinema_.tracking_subject(cinema.owner,cinema_now);
                const bool head_sampled=head_source.sample(anchor,base,now,cinema.subject.head);
                if(tracking){
                    if(!head_sampled){
                        cinema.subject.head=anchor.pivot;
                        cinema.subject.head[2]+=idle_cinema_.last_head_height();
                    }
                }else{
                    const auto heading=wuwa_actor_heading::read(anchor,source_reader_);
                    cinema.eligible=heading.valid&&head_sampled;
                    cinema.subject.yaw=heading.rotation[1];
                }
            }
            collision_backend.base=base;collision_backend.pawn=anchor.pawn;collision_backend.owner_thread=input.owner_thread.load();
            const auto sweep=[&](const Vec& from,const Vec& to,float radius){
                if(distance(from,to)<.01f)return true;
                const auto hit=collision_backend.sample({from,to,radius,1,anchor.pawn,selected.generation});
                return hit.valid&&!hit.initial_overlap&&!hit.blocking&&hit.time==1;
            };
            cinema_output=idle_cinema_.update(cinema,[&](const Vec& position,const Vec& focus){
                return sweep(focus,position,8)&&sweep(position,focus,2);
            },[&](const Vec& from,const Vec& to){return sweep(from,to,8);});
            if(cinema_output.override_view){
                std::copy(cinema_output.pose.position.begin(),cinema_output.pose.position.end(),cache.solved.location);
                std::copy(cinema_output.pose.rotation.begin(),cinema_output.pose.rotation.end(),cache.solved.rotation);
                cache.fov_override=cinema_output.pose.fov;
                cache.cinema_view=true;
                cache.stock_fallback=false;
            }
#endif
#ifdef WUWA_SETTINGS_PANEL

#endif
            cache.anchor=anchor; cache.guard=guard; cache.selection=selected; cache.player=player; cache.tick=now; cache.valid=true;
        }
        if (!cache.valid || cache.player!=player || !same_anchor_owner(cache.anchor,anchor) ||
            cache.selection.generation!=selected.generation || now-cache.tick>250) { ++blocked[6]; reason="NO_MATCHING_RECENT_MAIN_POSE"; return false; }
        if (role==wuwa_projection::Role::supporting && now-cache.tick>100) { ++blocked[6]; return false; }
        // A native fallback belongs to this caller. Replaying another caller's native
        // pose is still an override, even though no custom endpoint was accepted.
        if(role!=wuwa_projection::Role::begin_main&&cache.stock_fallback){reason="NATIVE_FALLBACK_AUXILIARY_PASSTHROUGH";return false;}
#ifdef WUWA_ANIMATED_HEAD_PROBE
        if(selected.mode==3 && !head_source.matches(anchor)) {
            cache.valid=false;
#ifdef WUWA_SETTINGS_PANEL
            body_follow.cancel();
#endif
            reason="HEAD_CACHED_IDENTITY_CHANGED";return false;
        }
#endif
        wuwa_native::ApplyContext context{site,pass,index,selected.mode,true,true,true,true,true,false,write_approved,
                                         role==wuwa_projection::Role::supporting};
#ifdef WUWA_SETTINGS_PANEL
        context.full_head_rotation_approved=cache.first_person_custom&&cache.full_head_rotation;
        context.gravity_rotation_approved=cache.gravity_rotation;
        context.shoulder_bank_roll_approved=cache.shoulder_bank_roll;
        context.shoulder_bank_roll_limit=cache.traversal_roll_limit;
        context.transition_to_original_approved=cache.transition_return;
        context.transition_rotation_approved=cache.transition_rotation;
#endif
#ifdef WUWA_FIRST_PERSON_PROBE
        context.experimental_eye_candidate_approved=selected.mode==3 && anchor.base_eye_readable;
#endif
        auto changed=original;
        if (!wuwa_native::apply_solver_pose(changed,cache.solved,context)) { ++blocked[7]; return false; }
        if (!enabled.load() || !input.time_allows(GetTickCount64()) || (!cache.transition_return&&GetTickCount64()>=input.lease_end.load()) ||
            session.selection().generation!=cache.selection.generation) return false;
        float fov_override{};
#ifdef WUWA_SETTINGS_PANEL
        fov_override=cache.fov_override;
#endif
        bool verified_render_fov=cache.transition_rotation||cache.cinema_view;
        if(role!=wuwa_projection::Role::begin_main&&cache.render_fov!=original.fov){
            fov_override=cache.render_fov;verified_render_fov=true;
        }
        if (!write(output,changed.pose,fov_override,verified_render_fov)) { reason="OWN_VIEW_OUTPUT_WRITE_FAILED"; fatal.store(true); return false; }
        if(role==wuwa_projection::Role::begin_main)cache.render_fov=fov_override?fov_override:original.fov;
#ifdef WUWA_SETTINGS_PANEL
        if(role==wuwa_projection::Role::begin_main&&cache.interaction_view)
            wuwa_interaction_view::director.confirm(now);
        if(role==wuwa_projection::Role::begin_main){
            using namespace wuwa_settings;
            using namespace wuwa_fp_sensory;
            const bool correct_view=panini_allowed();
            if(mailbox.attached&&selected.mode==3&&cache.near_eye_frame()&&!cache.transition_rotation&&
               (settings.fp_autofocus_dof_enabled||settings.fp_listener_at_eye||correct_view)){
                Frame sensory;
                std::copy_n(changed.pose.location,3,sensory.eye.begin());
                std::copy_n(changed.pose.rotation,3,sensory.rotation.begin());
                sensory.flags=(settings.fp_autofocus_dof_enabled?autofocus:0)|(sensory_focus_allowed?focus_allowed:0)|
                              (settings.fp_listener_at_eye?listener_at_eye:0)|(correct_view?panini:0);
                sensory.hfov=cache.render_fov;sensory.focus_strength=settings.fp_autofocus_dof_strength;
                sensory.panini_strength=settings.fp_panini_strength;
                mailbox.publish(sensory,anchor.pawn,anchor.controller,now,selected.generation,this,
                    +[](void* owner,uint64_t tick,uint64_t gen){return static_cast<Pipeline*>(owner)->view_guard_permitted(tick,gen);});
            }else mailbox.clear();
            if(!cinema_output.dof)clear_idle_cinema(cinema_hud_wanted);
            else{
                idle_cinema_pawn=anchor.pawn;idle_cinema_controller=anchor.controller;
                idle_cinema_frame_activity=cinema_activity;idle_cinema_frame_us=cinema_now;
                idle_cinema_dof_distance=cinema_output.distance;idle_cinema_dof_fstop=cinema_output.fstop;
                idle_cinema_dof_blur_amount=cinema_output.blur_amount;idle_cinema_dof_blur_radius=cinema_output.blur_radius;
                idle_cinema_dof_active=true;
            }
            idle_cinema_hide_hud=cinema_output.hide_hud;idle_cinema_letterbox=cinema_output.letterbox;
            idle_cinema_cut_fade=cinema_output.cut_fade;
            const int32_t prev_shot=idle_cinema_shot_index.exchange(cinema_output.shot,std::memory_order_relaxed);
            if(cinema_output.shot>=0){
                idle_cinema_force_start.store(false,std::memory_order_relaxed);
                if(cinema_output.shot!=prev_shot)idle_cinema_shot_seq.fetch_add(1,std::memory_order_relaxed);
            }
            idle_cinema_hud_wanted=cinema_hud_wanted;
        }
#endif
#ifdef WUWA_ACTION_POSE_TRACE
        if(role==wuwa_projection::Role::begin_main&&selected.mode==3&&action_trace_due_){
            try{
            auto& e=pending_action_trace_;e.tick=now;e.generation=selected.generation;e.actor=anchor.pawn;e.root=anchor.root;
            e.signals=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
#ifdef WUWA_ACTION_IDLE
            e.idle_phase=static_cast<int>(action_idle_result_.phase);e.idle_offset=action_idle_result_.offset;
            e.idle_heading=action_idle_result_.heading;e.idle_quality=action_idle_result_.quality;
            e.idle_reference=action_idle_result_.reference;e.idle_reliable=action_idle_result_.reliable;
#endif
            e.mesh=head_source.mesh_identity();e.asset=head_source.asset_identity();e.view_generation=head_source.view_generation();
            const auto& label=head_source.asset_label();std::memcpy(e.model.data(),label.data(),(std::min)(label.size(),e.model.size()-1));
            e.pose=head_source.diagnostic_pose(anchor);e.mode=settings.full_head_rotation?2:settings.follow_character?1:0;
            std::copy_n(original.pose.location,3,e.stock_position.begin());std::copy_n(original.pose.rotation,3,e.stock_angles.begin());
            std::copy_n(changed.pose.location,3,e.final_position.begin());std::copy_n(changed.pose.rotation,3,e.final_angles.begin());
            if(wuwa_action_trace::trace.capture_skin())e.skin_pose=head_source.diagnostic_skin_pose(anchor,e.pose);
            e.eyes[0]=head_source.raw_world();e.eyes[1]=head_source.last_world;e.eyes[2]=head_source.center_world();
            e.eye_valid[0]=e.eye_valid[1]=e.eye_valid[2]=true;
            if(const auto calibrated=head_source.diagnostic_calibrated_eye(e.pose)){e.eyes[3]=*calibrated;e.eye_valid[3]=true;}
            e.eyes[4]=pending_idle_.frame.candidate;e.eyes[5]=pending_idle_.frame.nominal;e.eye_valid[4]=e.eye_valid[5]=pending_idle_.frame.tick==cache.tick;
            e.profile=head_source.has_native_eye_profile();e.native_eye=head_source.native_eye_active();e.mask_active=head_source.current_mask_active(now);
            e.mask_requested=wuwa_native_mask::state.requested();e.mask_revision=wuwa_native_mask::state.revision();e.mask_feedback=wuwa_native_mask::state.feedback();
            e.fallback=cache.stock_fallback;e.transition=cache.transition_rotation;e.full_rotation=cache.full_head_rotation;e.fov=cache.render_fov;
            e.filter_alpha=head_source.filter_alpha();e.sample_delta_ms=head_source.sample_delta_ms();e.mouse_recent=input.manual_look(now);
            const auto keys=input.body_input.snapshot(now);e.keyboard_valid=keys.valid;e.keyboard_action=keys.action;e.keyboard_epoch=keys.epoch;
            e.keyboard_movement=keys.movement_revision;e.keyboard_actions=keys.action_revision;e.self_reason=self_reason;e.world_reason=collision_backend.reason;
            wuwa_action_trace::trace.record(e);
            }catch(...){wuwa_action_trace::trace.fault();}
        }
#endif
#ifdef WUWA_SETTINGS_PANEL
        if(role==wuwa_projection::Role::begin_main&&selected.mode==3&&!cache.stock_fallback){
            auto& exit=free_look_exit_;
            if(cache.free_look_active){
                exit.pawn=anchor.pawn;exit.generation=selected.generation;exit.was_active=true;
                exit.rotation=wuwa_gravity_view::local_angles(changed.pose,gravity);
            }
            exit.last_tick=now;
        }
        if(role==wuwa_projection::Role::begin_main&&(selected.mode==3||selected.mode==4||selected.mode==5))
            wuwa_shoulder_action::control.record_free_look(now,selected.mode,cache.free_look_active,cache.stock_fallback,
                original.pose.rotation,changed.pose.rotation,native_move,cache.action_yaw_offset);
#endif
#if defined(WUWA_WORLD_COLLISION)&&defined(WUWA_SETTINGS_PANEL)
        if(role==wuwa_projection::Role::begin_main&&cache.shoulder_dynamic&&(selected.mode==4||selected.mode==5))shoulder_collision_trace.committed(now,anchor.pawn,selected.generation,cache.shoulder_battle,cache.shoulder_vehicle,cache.stock_fallback,cache.shoulder_requested_distance,cache.shoulder_requested_fov,cache.shoulder_pivot,cache.shoulder_candidate,{changed.pose.location[0],changed.pose.location[1],changed.pose.location[2]},cache.render_fov,anchor.pivot,{original.pose.location[0],original.pose.location[1],original.pose.location[2]});
#endif
        if(role==wuwa_projection::Role::begin_main&&selected.mode!=0){
            last_custom_player=player;last_custom_controller=anchor.controller;last_custom_manager=guard.manager;
            last_custom_target=guard.target;last_custom_pawn=anchor.pawn;last_custom_tick=now;last_custom_generation=selected.generation;
        }
        if(role==wuwa_projection::Role::begin_main&&(selected.mode!=3||cache.first_person_custom)){
            const wuwa_transition::Frame committed{changed.pose,fov_override?fov_override:original.fov,
                transition_progress,cache.transition_rotation};
            transition.commit(committed,anchor.pivot,original,transition_now);
            if(cache.full_head_rotation)full_camera.committed(cache.transition_rotation);
        }
        int fade_mode=selected.mode;
#ifdef WUWA_SETTINGS_PANEL
        fade_mode=cache.near_eye_frame()&&cache.interaction_view<2?3:0;
        if(role==wuwa_projection::Role::begin_main)wuwa_settings::dot_eligible=
            selected.mode==3&&cache.first_person_custom&&!cache.stock_fallback&&!cache.transition_rotation&&!input.panel_open();
#endif
        fade_frame.accept(fade_mode,cache.tick,reinterpret_cast<uintptr_t>(input.window.load()));
#ifdef WUWA_SETTINGS_PANEL
        int projection_near_clip_tenths=cache.near_clip_tenths;
#ifdef WUWA_DEVELOPER
        // Keep collision placement unchanged so the near-plane comparison changes only projection output.
        if(selected.mode==3&&cache.near_eye_frame())projection_near_clip_tenths=wuwa_developer::projection_near_clip(wuwa_developer::store.active(),projection_near_clip_tenths);
#endif
#endif
        if(role==wuwa_projection::Role::begin_main)
            wuwa_switch_fade::state.rendered(selected.mode,selected.mode!=3||
                (!cache.stock_fallback&&(!settings.hide_head||head_source.fade_ready(now))),
                now,head_source.asset_label(),head_source.has_native_eye_profile(),head_source.current_mask_active(now),cache.stock_fallback);
#ifdef WUWA_ANIMATED_HEAD_PROBE
        if(role==wuwa_projection::Role::begin_main){
            auto witness=pending_render_identity_;witness.fov=cache.render_fov;
            // Near clipping starts during approach. Do not cut the model until
            // the eye itself owns the frame, including entry without a fade.
            witness.first_person_output=fade_mode==3&&!cache.transition_rotation;
            witness.exit_head_mask=cache.exit_head_mask;
#ifdef WUWA_SETTINGS_PANEL
            // Apply the near-eye crown/ear ring clearance across Low, Middle and High eye heights.
            witness.high_eye=witness.mask_output()&&settings.hide_head;
#endif
            std::copy_n(changed.pose.location,3,witness.eye.begin());std::copy_n(changed.pose.rotation,3,witness.rotation.begin());
            if(witness.mesh&&witness.mesh==head_source.mesh_identity()&&witness.asset==head_source.asset_identity()){
                witness.head=head_source.last_world;witness.head_valid=true;
            }
            wuwa_render_witness::bus.publish(witness);
#if defined(WUWA_SETTINGS_PANEL) && defined(WUWA_SELF_CLEARANCE)
            if(air_view&&witness.first_person_output&&!cache.transition_rotation){
                ++air_stats_.frames;
                air_stats_.dodge+=air_move==8;air_stats_.swing+=air_move==20;
                air_stats_.flying+=air_move==23;air_stats_.glide+=cache.gliding;
                const auto gap=wuwa_self::length(wuwa_self::sub(witness.eye,head_source.raw_world()));
                if(gap>air_stats_.peak_gap){
                    air_stats_.peak_gap=gap;air_stats_.peak_move=air_move;air_stats_.peak_tick=now;
                }
            }
            if((arm_framing_weight>0.05f||cache.water_framed)&&witness.first_person_output&&!cache.transition_rotation&&
               head_source.framing_masked()&&head_source.geometry().valid){
                wuwa_self::View rendered;
                rendered.position=witness.eye;rendered.fov=witness.fov;rendered.aspect=first_person_aspect();
                rendered.pitch=witness.rotation[0];rendered.yaw=witness.rotation[1];rendered.roll=witness.rotation[2];
                rendered.full_rotation=true;
                view_framing_.observe(rendered,head_source.geometry(),cache.water_framed,cache.diving);
            }
#endif
#ifdef WUWA_DEVELOPER
            if(developer_cache_tick_!=cache.tick||selected.mode!=3)developer_pending_={};
            developer_pending_.tick=now;developer_pending_.fallback=cache.stock_fallback;
            developer_pending_.projection_near_clip_tenths=cache.near_eye_frame()?projection_near_clip_tenths:-1;
            std::copy_n(changed.pose.location,3,developer_pending_.final.begin());std::copy_n(changed.pose.rotation,3,developer_pending_.angles.begin());
            wuwa_developer::publish(developer_pending_);
#endif
            render_update.accept();
#ifdef WUWA_BODY_MANAGED_FACING
            if(selected.mode==3&&cache.first_person_custom&&!cache.stock_fallback&&!cache.transition_rotation&&!cache.interaction_view){
                view_guard_fallback_since_=0;
                wuwa_view_guard::Scope scope{player,base,anchor.pawn,anchor.controller,anchor.root,witness.mesh,witness.asset,
                    selected.generation,now,this,+[](void* owner,uint64_t tick,uint64_t generation){return static_cast<Pipeline*>(owner)->view_guard_permitted(tick,generation);}};
                scope.input_blocked=+[](void* owner){return static_cast<Pipeline*>(owner)->input.panel_open();};
#if defined(WUWA_WORLD_COLLISION)&&defined(WUWA_SETTINGS_PANEL)
                const auto& body=pending_idle_.frame;
                const bool idle_performing=
#ifdef WUWA_ACTION_IDLE
                    action_idle_result_.phase==wuwa_action_idle::Phase::idle_performance;
#else
                    false;
#endif
                scope.idle_performing=idle_performing;
                scope.gliding=cache.gliding;
                scope.diving=cache.diving;scope.dive_pitch=cache.dive_pitch;
                if(form_view.mecha){
                    const auto signal=wuwa_action_signals::observer.read(anchor.pawn,anchor.controller,now);
                    scope.mecha_stunt=(signal.dynamic_flags&wuwa_mecha::stunt)!=0;
                }
#ifdef WUWA_ACTION_IDLE
                scope.torso_yaw_offset=action_idle_result_.torso_yaw_offset;
                scope.torso_yaw_offset_valid=action_idle_result_.torso_yaw_valid;
#endif
                if(!transformed&&!cache.gravity_rotation&&!idle_performing&&std::strcmp(self_reason,"SELF_ENVELOPE_AVOIDED")!=0&&
                   body.tick==cache.tick&&body.actor==anchor.pawn&&body.mesh==witness.mesh&&
                   body.asset==witness.asset&&body.kind==static_cast<unsigned>(wuwa_action_anchor::Kind::ground)&&body.chest_pose_valid)
                    scope.neck_safe_yaw_valid=wuwa_view_angle::neck_safe_yaw(witness.eye[0],witness.eye[1],body.raw_neck[0],body.raw_neck[1],scope.neck_safe_yaw);
#endif
                wuwa_view_guard::guard.publish(scope);
                view_guard_frame.accept();
            }else if(selected.mode==3&&cache.stock_fallback&&!cache.transition_rotation){
                // Absorb brief single-frame near-wall/collar fallbacks so FollowBody does not reset and re-snap the character.
                if(!view_guard_fallback_since_)view_guard_fallback_since_=now;
                if(now>=view_guard_fallback_since_&&now-view_guard_fallback_since_<160)view_guard_frame.accept();
            }else{
                view_guard_fallback_since_=0;
            }
#endif
#if defined(WUWA_WORLD_COLLISION)&&defined(WUWA_SETTINGS_PANEL)
            if(selected.mode==3&&cache.first_person_custom&&!cache.stock_fallback&&!cache.transition_rotation&&pending_idle_.frame.tick==cache.tick){
                auto idle=pending_idle_;std::copy_n(changed.pose.location,3,idle.render_eye.begin());
                std::copy_n(changed.pose.rotation,3,idle.render_angles.begin());idle_trace_.record(idle);
                wuwa_self::View rendered;rendered.position=idle.render_eye;rendered.pitch=idle.render_angles[0];rendered.yaw=idle.render_angles[1];
                rendered.roll=idle.render_angles[2];rendered.full_rotation=cache.gravity_rotation;rendered.fov=cache.render_fov;
                rendered.aspect=first_person_aspect();
                ground_trace_.record(idle,rendered,head_source.geometry(),pending_ground_trace_&&!input.panel_open());
            }else {idle_trace_.reset_tracking();ground_trace_.reset_tracking();}
#endif
        }
#endif
#ifdef WUWA_SETTINGS_PANEL
        if(role==wuwa_projection::Role::begin_main&&selected.mode==3&&cache.first_person_custom&&!cache.gravity_rotation&&!cache.transition_rotation&&
           !form_view.mecha&&!cache.interaction_view&&!input.panel_open()&&body_follow_available()&&wuwa_settings::store.body_preference().enabled){
#ifdef WUWA_BODY_MOVE_ARBITRATION
            if(wuwa_client::update40()&&input.eligible&&input.foreground()&&guard.camera_input_active&&!cache.stock_fallback)
                input.body_input.resume_game_axes();
#endif
            body_follow.publish(player,anchor,base,now,selected.generation,original.pose.rotation[1],input.owner_thread.load());
            body_frame.accepted=true;
        }
        if(role==wuwa_projection::Role::begin_main&&cache.near_eye_frame()&&projection_near_clip_tenths>0)
            wuwa_near_clip::pending={this,output,anchor.pawn,selected.generation,now,projection_near_clip_tenths};
#endif
        ++writes;
#ifdef WUWA_SETTINGS_PANEL
        if(role==wuwa_projection::Role::begin_main){
            if((selected.mode==4||selected.mode==5)&&!combat_stock)
                wuwa_shoulder_zoom::control.publish(shoulder_scope(anchor,selected.generation,now));
            else wuwa_shoulder_zoom::control.publish({});
            if((selected.mode==4||selected.mode==5)&&(!cache.stock_fallback||cache.native_shoulder)&&(!transformed||settings.shoulder_action_camera)&&!combat_stock)
                wuwa_shoulder_action::control.publish(shoulder_scope(anchor,selected.generation,now));
            else if(selected.mode==3&&settings.free_look&&!transformed&&!combat_stock)
                wuwa_shoulder_action::control.publish({anchor.pawn,anchor.controller,selected.generation,now,this,
                    +[](void* owner,uint64_t tick,uint64_t generation){return static_cast<Pipeline*>(owner)->view_guard_permitted(tick,generation);},
                    +[](void* owner){return static_cast<Pipeline*>(owner)->input.panel_open();}},form_view.suizhe);
            else wuwa_shoulder_action::control.publish({});
#ifdef WUWA_ANIMATED_HEAD_PROBE
            if(selected.mode==3&&!gravity.active&&!transformed&&!combat_stock&&!input.panel_open()){
                const auto& geometry=head_source.geometry();
                wuwa_swim_surface::state.publish({{anchor.pawn,anchor.controller,selected.generation,now,this,
                    +[](void* owner,uint64_t tick,uint64_t generation){return static_cast<Pipeline*>(owner)->view_guard_permitted(tick,generation);}},geometry.mesh,geometry.asset},previous_swim_guard);
            }else if(cache.shoulder_swimming&&!gravity.active&&!combat_stock&&!input.panel_open()&&pending_render_identity_.mesh){
                wuwa_swim_surface::state.publish({shoulder_scope(anchor,selected.generation,now),pending_render_identity_.mesh,pending_render_identity_.asset});
            }else wuwa_swim_surface::state.publish({});
#endif
        }
#endif
        if(selected.mode==3) { ++first_person_writes; last_base_eye_height=anchor.base_eye_height; }
        if (std::memcmp(original.pose.location,changed.pose.location,sizeof(changed.pose.location))!=0) ++changed_positions;
        if (role==wuwa_projection::Role::supporting) ++supporting_writes;
        if (role==wuwa_projection::Role::cached_query) ++cached_writes;
        reason=selected.mode==3 ? (fov_override?"FIRST_PERSON_SETTINGS_WRITTEN":"FIRST_PERSON_CANDIDATE_WRITTEN_FOV_PRESERVED") : "SHOULDER_POSE_WRITTEN_FOV_PRESERVED";
        return true;
    }
#ifdef WUWA_SETTINGS_PANEL
    wuwa_shoulder_zoom::Scope shoulder_scope(const wuwa_anchor::Snapshot& anchor,uint64_t generation,uint64_t now){
        return {anchor.pawn,anchor.controller,generation,now,this,
            +[](void* owner,uint64_t tick,uint64_t current){return static_cast<Pipeline*>(owner)->shoulder_scope_permitted(tick,current);},
            +[](void* owner){return static_cast<Pipeline*>(owner)->input.panel_open();}};
    }
    bool shoulder_scope_permitted(uint64_t now,uint64_t generation)const{
        const auto selected=session.selection();return enabled&&!fatal&&input.installed&&input.enabled&&input.eligible&&input.foreground()&&
            (selected.mode==4||selected.mode==5)&&selected.generation==generation&&input.time_allows(now)&&now<input.lease_end;
    }
    bool view_guard_permitted(uint64_t now,uint64_t generation)const{
        const auto selected=session.selection();
        return enabled&&!fatal&&input.installed&&input.enabled&&input.eligible&&input.foreground()&&
            input.desired_mode==3&&selected.mode==3&&selected.generation==generation&&input.time_allows(now)&&now<input.lease_end;
    }
    bool body_follow_available()const{
#ifdef WUWA_SIDE_FIXTURE
        return fixture_body_follow;
#else
        return true;
#endif
    }
    bool verify_body_profile(uintptr_t base){return body_follow_available()&&body_follow.verify(base);}
    uintptr_t body_face_address()const{return body_follow_available()?body_follow.face_address():0;}
    uintptr_t body_physics_address(){return body_follow_available()?body_follow.physics_address():0;}
    void body_hook_ready(bool ready){body_follow.hook_ready(ready&&body_follow_available());}
    void release_body_control(){body_follow.cancel();}
    uint64_t body_request_trace(std::ostream& out){return body_follow.drain_requests(out);}
    wuwa_body_evidence::Target body_evidence_target()const{return body_follow.evidence_target();}
    void expire_body_target(){
        const auto preference=wuwa_settings::store.body_preference();
        body_follow.configure(body_follow_available()&&preference.enabled,preference.revision);
        body_follow.expire(GetTickCount64());
    }
    void body_rotation(uintptr_t pawn,float* rotation,float dt,uintptr_t caller,wuwa_tick_body::Native original){
        if(!body_follow_available()){original(pawn,rotation,dt);return;}
        const auto now=GetTickCount64();
        const auto selected=session.selection();
        const auto preference=wuwa_settings::store.body_preference();
        const bool requested=body_follow_available()&&preference.enabled;
        body_follow.configure(requested,preference.revision);
        const bool allowed=enabled&&!fatal&&input.installed&&input.enabled&&input.eligible&&
            input.foreground()&&!input.panel_open()&&input.desired_mode==3&&selected.mode==3&&
            input.time_allows(now)&&now<input.lease_end&&requested;
        body_follow.dispatch(pawn,rotation,dt,caller,now,allowed,selected.mode,selected.generation,original);
    }
    void body_physics(uintptr_t movement,float dt,wuwa_tick_body::NativePhysics original){
        const auto now=GetTickCount64();const auto selected=session.selection();
        const bool allowed=enabled&&!fatal&&input.installed&&input.enabled&&input.eligible&&
            input.foreground()&&!input.panel_open()&&input.desired_mode==3&&selected.mode==3&&
            input.time_allows(now)&&now<input.lease_end&&body_follow_available()&&wuwa_settings::store.body_preference().enabled;
        body_follow.dispatch_physics(movement,dt,now,allowed,selected.mode,selected.generation,original);
    }
    bool apply_near_clip(const wuwa_near_clip::Ticket& ticket,void* output){
        if(ticket.owner!=this)return false;
        std::scoped_lock lock(mutex);
        const auto selected=session.selection();
        if(actor_eye_tick_&&ticket.tick==actor_eye_tick_&&ticket.actor==pending_render_identity_.pawn&&
           ticket.generation==selected.generation&&GetCurrentThreadId()==view_thread&&enabled&&!fatal&&
           input.time_allows(GetTickCount64())&&GetTickCount64()-ticket.tick<100){
            float stock{};
            return wuwa_near_clip::write(output,ticket.tenths,stock);
        }
        if(!enabled||fatal||!input.time_allows(GetTickCount64())||(!cache.transition_return&&GetTickCount64()>=input.lease_end)||
           GetCurrentThreadId()!=view_thread||!cache.valid||!cache.near_eye_frame()||
           (selected.mode!=3&&!cache.transition_near_head)||selected.generation!=ticket.generation||cache.selection.generation!=ticket.generation||
           cache.anchor.pawn!=ticket.actor||GetTickCount64()<ticket.tick||GetTickCount64()-ticket.tick>250)return false;
        float stock{};const bool applied=wuwa_near_clip::write(output,ticket.tenths,stock);
        if(applied){++near_clip_writes;last_stock_near_clip=stock;}else ++near_clip_rejected;
        return applied;
    }
#endif
    void report(std::ostream& file,bool detailed=true) const {
#ifdef WUWA_ACTION_POSE_TRACE
        wuwa_action_trace::trace.report(file);
#endif
        std::scoped_lock lock(mutex);
        file<<"\"detailed_diagnostics\":"<<(detailed?"true":"false")<<',';
#ifdef WUWA_ACTION_IDLE
        const auto cur_settings=wuwa_settings::store.get();
        const bool idle_enabled=wuwa_action_idle::enabled.load()&&cur_settings.action_compensation;
        const bool attack_enabled=wuwa_action_idle::enabled.load()&&cur_settings.attack_compensation;
        file<<"\"action_camera\":{\"idle_enabled\":"<<(idle_enabled?"true":"false")
            <<",\"attack_enabled\":"<<(attack_enabled?"true":"false")
            <<",\"phase\":"<<static_cast<int>(action_idle_result_.phase)<<",\"offset\":"<<action_idle_result_.offset
            <<",\"reference\":"<<(action_idle_result_.reference?"true":"false")<<",\"reliable\":"<<(action_idle_result_.reliable?"true":"false")<<"},";
#endif
        file<<"\"same_target_resumes\":"<<same_target_resumes<<',';
        file<<"\"observer_eye_unrefined_frames\":"<<observer_eye_unrefined_frames<<',';
        file<<"\"native_mask_newer_ack_rechecks\":"<<wuwa_native_mask::state.newer_ack_rechecks()<<',';
        file<<"\"main_outcomes\":[";
        const auto outcomes=std::min<uint64_t>(main_outcome_count_,main_outcomes_.size());
        for(uint64_t i=0;i<outcomes;++i){
            if(i)file<<',';
            const auto& e=main_outcomes_[(main_outcome_count_-outcomes+i)%main_outcomes_.size()];
            const auto pose=[&](const wuwa_native::Pose& value){
                file<<'[';
                for(size_t axis=0;axis<6;++axis){
                    if(axis)file<<',';
                    const auto n=axis<3?value.location[axis]:value.rotation[axis-3];
                    if(std::isfinite(n))file<<n;else file<<"null";
                }
                file<<']';
            };
            file<<"{\"tick\":"<<e.tick<<",\"mode\":"<<e.mode<<",\"panel\":"<<(e.panel?"true":"false")
                <<",\"written\":"<<(e.written?"true":"false")<<",\"stock_fallback\":"<<(e.stock_fallback?"true":"false")<<",\"native_eye\":"<<(e.native_eye?"true":"false")
                <<",\"model_eye\":"<<(e.model_eye?"true":"false")<<",\"reason\":"<<capture::quoted(e.reason)<<",\"stock\":";
            pose(e.stock);file<<",\"rendered\":";pose(e.rendered);
            file<<",\"stock_fov\":";if(std::isfinite(e.stock_fov))file<<e.stock_fov;else file<<"null";
            file<<",\"render_fov\":";if(std::isfinite(e.render_fov))file<<e.render_fov;else file<<"null";file<<'}';
        }
        file<<"],";
        file<<"\"cpu_timing\":{\"scope\":\"MAIN_CALLBACK_NOT_FRAME_OR_GPU\",\"main_work\":";main_work_.report(file);
        file<<",\"main_lock_wait\":";main_wait_.report(file);
        file<<",\"joint_scope\":\"EYE_PROJECTION_AND_BODY_WORLD_SOLVE\",\"joint_level\":";joint_work_[0].report(file);
        file<<",\"joint_down_below_minus25\":";joint_work_[1].report(file);
        file<<",\"joint_level_queries\":"<<joint_queries_[0]<<",\"joint_down_queries\":"<<joint_queries_[1]<<"},";
        file<<"\"slow_main_total\":"<<slow_main_count_<<",\"slow_main\":[";
        const auto timing_count=std::min<uint64_t>(slow_main_count_,slow_main_.size());
        for(uint64_t i=0;i<timing_count;++i){
            if(i)file<<',';
            const auto& timing=slow_main_[(slow_main_count_-timing_count+i)%slow_main_.size()];
            file<<"{\"tick\":"<<timing.tick<<",\"gap_us\":"<<timing.gap_us<<",\"wait_us\":"<<timing.wait_us
                <<",\"work_us\":"<<timing.work_us<<",\"reason\":\""<<timing.reason<<"\"}";
        }
        file<<"],";
#ifdef WUWA_SETTINGS_PANEL
        const auto settings=wuwa_settings::store.get();
        body_follow.report(file,body_follow_available());
        combat_source.report(file);
        file<<"\"fast_character_rebinds\":"<<fast_character_rebinds<<',';
        file<<"\"suizhe_look_frames\":"<<suizhe_look_frames_<<",\"suizhe_mouse_frames\":"<<suizhe_mouse_frames_
            <<",\"suizhe_stick_frames\":"<<suizhe_stick_frames_<<',';
        file<<"\"combat_transition_frames\":"<<combat_transition_frames<<',';
        file<<"\"combat_original_enabled\":"<<(settings.combat_original?"true":"false")
            <<",\"combat_state_reads\":"<<combat_source.reads<<",\"combat_state_failures\":"<<combat_source.failures
            <<",\"combat_active_frames\":"<<combat_source.active_frames<<",\"combat_stock_frames\":"<<combat_stock_frames
            <<",\"combat_switches\":"<<combat_switches_<<",\"combat_manual_changes\":"<<combat_manual_changes_
            <<",\"combat_restores\":"<<combat_restores_
            <<",\"combat_state_reason\":\""<<combat_source.last.reason<<"\",\"combat_game_verified\":false,";
        file<<"\"camera_transition_duration_ms\":"<<transition_duration()<<",\"camera_transition_frames\":"<<transition_frames
            <<",\"camera_transition_rejected\":"<<transition_rejected<<",\"camera_transition_progress\":"<<transition_progress
            <<",\"body_camera_yaw_limited\":false,";
        wuwa_switch_fade::state.report(file);
        full_camera.report(file);
        file<<"\"framing_hair_frames\":"<<view_framing_.hair_frames<<",\"framing_arm_frames\":"<<view_framing_.arm_frames
            <<",\"framing_peak_push_cm\":"<<view_framing_.peak_push<<",\"framing_peak_pull_cm\":"<<view_framing_.peak_pull
            <<",\"framing_peak_lower_cm\":"<<view_framing_.peak_lower
            <<",\"arm_projection_samples\":"<<view_framing_.arm_samples<<",\"both_arms_in_frame\":"<<view_framing_.both_arms_in_frame
            <<",\"swim_arm_samples\":"<<view_framing_.swim_samples<<",\"swim_both_arms\":"<<view_framing_.swim_both
            <<",\"dive_arm_samples\":"<<view_framing_.dive_samples<<",\"dive_both_arms\":"<<view_framing_.dive_both<<',';
        const auto fade=wuwa_fade::gate.snapshot(GetTickCount64(),reinterpret_cast<uintptr_t>(GetForegroundWindow()));
        file<<"\"fade_gate_armed\":"<<(fade.armed?"true":"false")<<",\"fade_gate_reason\":\""<<fade.reason
            <<"\",\"fade_gate_revision\":"<<fade.revision<<",\"fade_gate_published_revision\":"<<fade.published_revision
            <<",\"fade_gate_publications\":"<<fade.publications<<",\"fade_gate_stale_publications\":"<<fade.stale_publications<<',';
        file<<"\"settings_version\":\"0.4.16-clean-panel.1\",\"fov_override\":"<<settings.fov
            <<",\"high_eye_weight\":"<<eye_height_transition_.weight()
            <<",\"dot_crosshair\":"<<(settings.dot_crosshair?"true":"false")
            <<",\"animation_shake_percent\":"<<settings.shake<<",\"rotation_shake_control\":false,"
            <<"\"follow_character_view\":"<<(settings.follow_character?"true":"false")
            <<",\"follow_stability_percent\":"<<settings.follow_stability
            <<",\"face_motion_percent\":"<<settings.face_motion
            <<",\"follow_head_position\":"<<(settings.follow_head_position?"true":"false")
            <<",\"full_head_rotation_enabled\":"<<(settings.full_head_rotation?"true":"false")
            <<",\"full_head_upright_calibrated\":"<<(full_head_calibrated?"true":"false")
            <<",\"full_head_waiting_frames\":"<<full_head_waiting_frames
            <<",\"actor_heading_samples\":"<<actor_heading_samples<<",\"actor_heading_failures\":"<<actor_heading_failures
            <<",\"character_facing_view_enabled\":false"
            <<",\"limit_turning_enabled\":"<<(wuwa_settings::store.active().character_facing_view?"true":"false")<<",\"limit_turning_mode\":\"PITCH_ONLY_FREE_YAW\""
            <<",\"last_actor_yaw\":"<<last_actor_yaw<<",\"last_game_view_yaw\":"<<last_control_yaw
            <<",\"body_follow_camera_enabled\":"<<(body_follow_available()&&wuwa_settings::store.body_preference().enabled?"true":"false")
            <<",\"body_follow_camera_fixed_on\":"<<(settings.hide_head?"true":"false")<<",\"hide_head_enabled\":"<<(settings.hide_head?"true":"false")<<",\"action_lowering_removed\":true,\"extra_head_position_removed\":true"
            <<",\"climb_correction_enabled\":"<<(settings.climb_correction?"true":"false")
            <<",\"shoulder_preset\":"<<settings.shoulder_preset
            <<",\"shoulder_right\":"<<(settings.shoulder_right?"true":"false")
            <<",\"shoulder_action_fov_enabled\":"<<(settings.shoulder_action_camera?"true":"false")
            <<",\"shoulder_fov_override\":"<<settings.shoulder_fov
            <<",\"shoulder_near_cm\":150,\"shoulder_middle_cm\":200,\"shoulder_far_cm\":300,\"shoulder_far_below_stock_cm\":10"
            <<",\"cycle_key\":"<<settings.cycle_key<<",\"cycle_modifiers\":"<<settings.cycle_modifiers
            <<",\"settings_key\":"<<settings.settings_key<<",\"settings_modifiers\":"<<settings.settings_modifiers<<",\"shoulder_lateral_cm\":"<<settings.shoulder_lateral_cm
            <<",\"shoulder_height_tenths_cm\":"<<settings.shoulder_height_tenths_cm
            <<",\"swimming_auto_follow\":"<<(wuwa_settings::swimming_auto_follow.load()?"true":"false")
            <<",\"follow_drift_degrees\":"<<wuwa_settings::follow_drift_degrees.load()
            <<",\"character_view_mouse_look\":true,\"raw_mouse_observed\":"<<(input.raw_mouse_seen?"true":"false")<<',';
        file<<"\"near_clip_tenths_cm\":"<<wuwa_settings::store.active().near_clip_tenths<<",\"saved_near_clip_tenths_cm\":"<<settings.near_clip_tenths<<",\"near_clip_projection_writes\":"<<near_clip_writes
            <<",\"near_clip_projection_rejected\":"<<near_clip_rejected<<",\"last_game_near_clip_cm\":"<<last_stock_near_clip
            <<",\"near_clip_global_modified\":false,";
        file<<"\"compact_first_person_world_frames\":"<<compact_first_person_world_frames<<',';
        file<<"\"shoulder_action_camera\":";wuwa_shoulder_action::control.report(file);file<<',';
#if defined(WUWA_ANIMATED_HEAD_PROBE) && defined(WUWA_SELF_CLEARANCE)
        file<<"\"shoulder_composition_frames\":";shoulder_composition_.report(file);file<<',';
#endif
        file<<"\"climb_reference_filtered_frames\":"<<climb_view.filtered_frames
            <<",\"fixed_climb_eye_frames\":"<<view_framing_.fixed_climb_frames<<",\"fixed_glide_eye_frames\":"<<view_framing_.fixed_glide_frames
            <<",\"climb_reference_bounded_frames\":"<<climb_view.bounded_frames<<',';
        file<<"\"compact_climb_world_frames\":"<<compact_climb_world_frames<<',';
        file<<"\"air_view\":{\"frames\":"<<air_stats_.frames<<",\"dodge\":"<<air_stats_.dodge
            <<",\"swing\":"<<air_stats_.swing<<",\"flying\":"<<air_stats_.flying<<",\"glide\":"<<air_stats_.glide
            <<",\"peak_eye_gap_cm\":"<<air_stats_.peak_gap<<",\"peak_move\":"<<air_stats_.peak_move
            <<",\"peak_tick\":"<<air_stats_.peak_tick<<"},";
        file<<"\"cursor_visible_main_frames\":"<<cursor_presence.visible_camera_frames
            <<",\"cursor_visible_strong_guard_frames\":"<<cursor_presence.strong_guard_cursor_frames<<',';
        file<<"\"cursor_lease_sessions\":"<<wuwa_panel_cursor::control.sessions.load()
            <<",\"cursor_control_ready\":"<<(wuwa_panel_cursor::control.ready()?"true":"false")
            <<",\"cursor_recenters_blocked\":"<<wuwa_panel_cursor::control.recenters_blocked.load()
            <<",\"cursor_clips_blocked\":"<<wuwa_panel_cursor::control.clips_blocked.load()
            <<",\"cursor_captures_blocked\":"<<wuwa_panel_cursor::control.captures_blocked.load()
            <<",\"cursor_visibility_restores\":"<<wuwa_panel_cursor::control.visibility_restores.load()
            <<",\"cursor_capture_restores\":"<<wuwa_panel_cursor::control.capture_restores.load()
            <<",\"cursor_clip_restores\":"<<wuwa_panel_cursor::control.clip_restores.load()<<',';
#endif
#ifdef WUWA_WORLD_COLLISION
        if(detailed){file<<"\"shoulder_world_sweep\":";shoulder_collision_trace.report(file);file<<',';}
        action_state_source.report(file);sprint_source.report(file);
        if(detailed){joint_solver.report_failures(file);follow_trace.report(file);idle_trace_.report(file);ground_trace_.report(file);}
        if(detailed){ground_framing_.report(file);ground_recovery_.report(file);}
        file<<"\"ground_follow_policy\":\"BODY_RELATIVE_FACE_PITCH_YAW_CONTROL_ADDITIVE\",\"ground_follow_rate_limit_deg_s\":240,";
#ifdef WUWA_SETTINGS_PANEL
        file<<"\"ground_follow_position\":\""<<(settings.follow_head_position?"DAMPED_8CM_ANIMATED_HEAD":"STABLE_RECONSTRUCTED_HEAD")
            <<"\",\"climb_correction_bypassed_frames\":"<<climb_correction_bypassed_frames<<',';
        file<<"\"attack_lowering_preview\":"<<(settings.attack_preview?"true":"false")
            <<",\"attack_lowering_trigger\":\"LEFT_MOUSE_INPUT_PREVIEW_NOT_NATIVE_ATTACK_STATE\",\"attack_preview_frames\":"<<attack_preview_frames
            <<",\"attack_preview_last_cm\":"<<attack_preview_last_cm<<",\"attack_preview_release_hold_ms\":650,";
        file<<"\"sprint_lowering_enabled\":"<<(settings.sprint_lowering?"true":"false")<<",\"sprint_lowering_frames\":"<<sprint_lowering_frames
            <<",\"action_lowering_frames\":"<<action_lowering_frames<<",\"action_lowering_last_cm\":"<<attack_preview_last_cm<<",\"action_lowering_combination\":\"MAX_3_CM_NOT_ADDITIVE\",";
#endif
        file<<"\"action_anchor_version\":\"0.3.1-settings.3\",\"first_person_body_test\":\"CAMERA_SPHERE_AND_HEAD_NEAR_VIEW_ONLY\",\"first_person_pitch_translation\":false,\"action_climb_anchor_frames\":"<<action_anchor.climb_frames
            <<",\"action_swim_anchor_frames\":"<<action_anchor.swim_frames<<",\"action_anchor_recovery_frames\":"<<action_anchor.recovery_frames
            <<",\"automatic_swim_follow_frames\":"<<automatic_swim_follow_frames<<",\"stabilized_climb_frames\":"<<stabilized_climb_frames
            <<",\"mecha\":{\"first\":"<<mecha_first_frames_<<",\"shoulder\":"<<mecha_shoulder_frames_
            <<",\"motion\":"<<mecha_motion_frames_<<",\"last_move\":"<<mecha_last_move_<<",\"flags_seen\":"<<mecha_seen_flags_
            <<",\"blend_frames\":"<<mecha_blend_frames_<<",\"aerial_frames\":"<<mecha_aerial_frames_
            <<",\"aerial_failures\":"<<mecha_aerial_failures_<<",\"peak_eye_cm\":"<<mecha_peak_eye_offset_
            <<",\"stunt_frames\":"<<mecha_stunt_frames_<<",\"stunt_control_locks\":"<<mecha_stunt_locks_
            <<",\"last_drop_tick\":"<<mecha_drop_tick_<<",\"last_drop\":"<<capture::quoted(mecha_drop_reason_)<<"}"
            <<",\"gravity_first_person_frames\":"<<gravity_first_frames<<",\"gravity_shoulder_frames\":"<<gravity_shoulder_frames
            <<",\"climb_stock_fallbacks\":"<<climb_stock_fallbacks<<",\"swim_stock_fallbacks\":"<<swim_stock_fallbacks
            <<",\"swim_entries\":"<<swim_entries<<",\"swim_entry_samples\":"<<swim_entry_samples<<",\"swim_entry_fallbacks\":"<<swim_entry_fallbacks
            <<",\"action_anchor_bounded_frames\":"<<action_anchor.bounded_frames<<",\"action_anchor_calibrations\":"<<action_anchor.calibrations
            <<",\"action_anchor_entry_calibrations\":"<<action_anchor.entry_calibrations
            <<",\"action_anchor_max_head_deviation\":"<<action_anchor.maximum_head_deviation
            <<",\"action_anchor_reason\":\""<<action_anchor.reason<<"\","
            <<"\"action_chest_filtered_frames\":"<<action_anchor.chest_filtered_frames<<','
            <<"\"first_person_joint_version\":\"0.4.16-audit.7\",\"joint_origin\":\"CURRENT_ROOT_THEN_CALIBRATED_EYE_THEN_HEAD_VALIDATED\",\"joint_solved_frames\":"<<joint_solver.solved_frames
            <<",\"joint_origin_probes\":"<<joint_solver.origin_probes<<",\"joint_origin_rejected\":"<<joint_solver.origin_rejected
            <<",\"joint_continuity_attempts\":"<<joint_solver.continuity_attempts<<",\"joint_continuity_recovered\":"<<joint_solver.continuity_recovered
            <<",\"joint_level_retractions\":"<<joint_solver.level_retractions<<",\"joint_no_bounded_point\":"<<joint_solver.no_bounded_point
            <<",\"joint_bad_input\":"<<joint_solver.bad_input
            <<",\"joint_water_origin_frames\":"<<joint_solver.water_origin_frames
            <<",\"joint_head_origin_attempts\":"<<joint_solver.head_origin_attempts
            <<",\"joint_head_origin_frames\":"<<joint_solver.head_origin_frames
            <<",\"joint_head_origin_rejected\":"<<joint_solver.head_origin_rejected
            <<",\"joint_eye_origin_attempts\":"<<joint_solver.eye_origin_attempts
            <<",\"joint_eye_origin_frames\":"<<joint_solver.eye_origin_frames
            <<",\"joint_eye_origin_rejected\":"<<joint_solver.eye_origin_rejected
            <<",\"joint_max_queries_per_frame\":16"
            <<",\"joint_held_frames\":"<<joint_solver.held_frames<<",\"joint_unresolved_frames\":"<<joint_solver.unresolved_frames
            <<",\"joint_invalid_queries\":"<<joint_solver.invalid_queries<<",\"joint_peak_queries_per_frame\":"<<joint_solver.peak_queries
            <<",\"joint_max_correction\":"<<joint_solver.max_correction<<",\"joint_max_correction_step\":"<<joint_solver.max_correction_step
            <<",\"joint_validated_temporal_steps\":"<<joint_solver.validated_temporal_steps<<",\"joint_necessary_fast_steps\":"<<joint_solver.necessary_fast_steps
            <<",\"joint_radius\":"<<joint_solver.last_radius<<",\"joint_skin\":"<<joint_solver.last_skin
            <<",\"joint_max_offset\":24,\"joint_max_vertical_offset\":"<<joint_solver.last_vertical_limit<<',';
#endif
#ifdef WUWA_SELF_CLEARANCE
        file<<"\"self_clearance_compiled\":true,\"self_avoided_frames\":"<<self_avoided
            <<",\"self_temporal_hold\":true,\"self_hold_frames\":"<<self_solver.held_frames
            <<",\"self_release_frames\":"<<self_solver.released_frames
            <<",\"self_last_correction_step\":"<<self_solver.last_correction_step
            <<",\"self_max_correction_step\":"<<self_solver.max_correction_step
            <<",\"self_correction_reversals\":"<<self_solver.correction_reversals
            <<",\"first_person_cached_queries_preserved\":"<<first_person_queries_preserved
            <<",\"query_feedback_isolation_experimental\":true,\"animation_runtime_verified\":false"
            <<",\"self_stock_fallbacks\":"<<self_fallbacks<<",\"self_world_conflicts\":"<<self_world_conflicts
            <<",\"last_self_move\":"<<last_self_move<<",\"max_self_move\":"<<max_self_move
            <<",\"last_self_part\":"<<capture::quoted(last_self_part)<<",\"self_reason\":"<<capture::quoted(self_reason)
            <<",\"client_near_plane_verified\":false,\"self_mesh_geometry_verified\":false,";
#endif
#ifdef WUWA_WORLD_COLLISION
        file<<"\"world_collision_backend_compiled\":true,\"world_collision_game_verified\":false"
            <<",\"collision_queries\":"<<collision_backend.queries<<",\"collision_hits\":"<<collision_backend.hits
            <<",\"collision_initial_overlaps\":"<<collision_backend.overlaps<<",\"collision_query_failures\":"<<collision_backend.failures
            <<",\"collision_retractions\":"<<collision_retractions<<",\"collision_stock_fallbacks\":"<<collision_stock_fallbacks
            <<",\"collision_channel_query\":"<<collision_backend.last_channel
            <<",\"collision_reason\":"<<capture::quoted(collision_backend.reason)<<',';
#endif
#ifdef WUWA_ANIMATED_HEAD_PROBE
        file<<"\"animated_head_enabled\":true,";head_source.report(file);file<<',';
#ifdef WUWA_SETTINGS_PANEL
        file<<"\"observer_eye\":";observer_eye.report(file);file<<',';
        file<<"\"torso_eye_alignment\":";torso_eye.report(file);file<<',';
#endif
#endif
        file << "\"calls\":" << calls << ",\"pose_writes\":" << writes << ",\"position_changes\":" << changed_positions
             << ",\"first_person_pose_writes\":" << first_person_writes << ",\"first_person_candidate_blocked\":" << first_person_blocked
             << ",\"last_base_eye_height\":" << last_base_eye_height
             << ",\"last_first_person_pitch\":" << last_first_person_pitch
             << ",\"last_first_person_forward\":" << last_first_person_forward
             << ",\"observed_camera_actor_profile\":" << (observed_camera_profile ? "true" : "false")
             << ",\"main_begins\":" << main_begins << ",\"scene_calls\":" << scenes << ",\"view_thread\":" << view_thread
             << ",\"supporting_projection_writes\":" << supporting_writes << ",\"cached_query_writes\":" << cached_writes
             << ",\"last_reason\":" << capture::quoted(reason) << ",\"last_gameplay_guard\":{\"readable\":" << (last_guard.readable ? "true" : "false")
             << ",\"allowed\":" << (last_guard.allowed ? "true" : "false") << ",\"reason\":" << capture::quoted(last_guard.reason)
             << ",\"cursor_flags\":" << last_guard.cursor_flags << ",\"ignore_move\":" << static_cast<unsigned>(last_guard.ignore_move)
             << ",\"ignore_look\":" << static_cast<unsigned>(last_guard.ignore_look) << ",\"target\":" << capture::quoted(capture::hex(last_guard.target))
             << ",\"pending_target\":" << capture::quoted(capture::hex(last_guard.pending)) << "},\"blocked_counts\":[";
        for (size_t i=0;i<blocked.size();++i) { if (i) file<<','; file<<blocked[i]; }
        file << "],\"classified_roles_before_guards\":{\"blocked\":" << role_counts[0]
             << ",\"begin_main\":" << role_counts[1] << ",\"scene\":" << role_counts[2]
             << ",\"supporting\":" << role_counts[3] << ",\"cached_query\":" << role_counts[4]
             << "},\"observation_changes\":" << observation_changes << ",\"observation_limit\":" << observations.size()
             << ",\"observations_dropped\":" << (observation_changes-observation_count) << ",\"latest_object_observation\":";
        report_observation(file,latest);
        file << ",\"object_observations\":[";
        for (size_t i=0;i<observation_count;++i) { if (i) file<<','; report_observation(file,observations[i]); }
        file << ']';
    }
};
}
