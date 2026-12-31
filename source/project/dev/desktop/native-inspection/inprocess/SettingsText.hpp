#pragma once
#include <array>
#include <string_view>
#include <algorithm>

namespace wuwa_settings_text {
enum class Id {
    title,close,general,first_person,motion,shoulder,head_display,hide_on,hide_off,first_only,linked,independent,
    body_follow,view_limits,body_help,fov,fov_game,shake,idle_turn_speed,idle_turn_off,motion_page,view_mode,stable,follow,full,
    stable_help,follow_help,full_help,head_stable,head_restore,smoothing,amount,amount_zero,stable_mouse,
    first_page,linked_status,swim_status,stable_status,offset_status,waiting,shoulder_side,left,right,
    shoulder_height,low_height,middle_height,high_height,zoom_help,height_help,separate_first,battle,battle_toggle,language,
    shortcut,record,default_key,invalid_key,record_help,shortcut_help,reset,save,hud,hud_toggle,hud_delay,hud_scale,hud_help,hud_auto_hide,hud_hidden_help,hud_kept_help,dynamic_fov,dynamic_fov_help,dynamic_fov_scope,plot_clean_ui,action_camera,hud_none,hud_partial,hud_all,hud_guidance,hud_timing,hud_independent,hud_enable,center,free_look,free_look_help,settings_shortcut,shoulder_distance,shoulder_position,composition_help,action_compensation,action_compensation_help,body_mode,body_off,need_head,need_hud,hud_show_help,hud_all_help,hud_immediate_help,hud_timed_help,shake_overridden,action_camera_help,game_default,eye_height,eye_low,eye_middle,eye_high,hair_on,hair_off,hud_custom,hud_minimap,hud_quest,hud_party,hud_role,hud_skills,hud_ping,hud_markers,hud_dialogue,hud_stamina,hud_open_map,hud_map_title,hud_map_legend,hud_always,hud_outcombat,hud_scope,hud_items,    dot_crosshair,shoulder_quick_adjust,shoulder_quick_hint,shoulder_quick_hint2,gamepad_cycle,fp_dynamics,fp_dynamics_help,
    idle_compensation,attack_compensation,diag_title,diag_open,diag_all_ok,diag_blocked,diag_waiting,
    diag_sec_base,diag_sec_facing,diag_sec_view,diag_sec_hud,diag_sec_action,diag_status_ok,diag_status_wait,diag_status_blocked,flight_dynamic_chase,flight_dynamic_chase_help,
    fp_module_title,fp_module_off_help,shoulder_module_title,shoulder_module_off_help,diag_status_off,
    soaring_camera,soaring_intensity,soaring_takeoff_shot,motorcycle_camera,motorcycle_intensity,motorcycle_auto_follow,mecha_camera,mecha_intensity,dynamic_camera_help,
    shoulder_idle_cinema,shoulder_idle_delay_short,fp_sensory,fp_autofocus,eye_advanced,eye_forward_cm,eye_vertical_cm,
    combat_off,combat_fp_shoulder,combat_fp_orig,combat_all_orig,
    combat_help_0,combat_help_1,combat_help_2,combat_help_3,
    fp_headbob,fp_headbob_off,fp_autofocus_help,diag_log_hint,fp_listener,fp_distortion,fp_distortion_help,panini_paused,panini_checking,body_adaptive,body_adaptive_help,diag_mask,hud_shortcuts,hud_shortcut_reveal,hud_shortcut_hide,hud_shortcut_help,ps_camera,ps_hud,ps_nav,xb_camera,xb_nav,xb_hud,ui_scale,settings_pad_hint,count
};
inline constexpr std::array<std::array<const wchar_t*,3>,static_cast<size_t>(Id::count)> entries{{
    {L"相机设置 · V1.3.5",L"Camera settings · V1.3.5",L"カメラ設定・V1.3.5"},
    {L"关闭 ×",L"Close ×",L"閉じる ×"},
    {L"通用",L"General",L"一般"},
    {L"第一人称",L"First person",L"一人称"},
    {L"动作跟随",L"Motion",L"動作追従"},
    {L"越肩",L"Shoulder",L"肩越し"},
    {L"第一人称头部显示",L"Head visibility in first person",L"一人称での頭部表示"},
    {L"隐藏头部：已开启",L"Hide head: On",L"頭部を非表示：オン"},
    {L"隐藏头部：未开启",L"Hide head: Off",L"頭部を非表示：オフ"},
    {L"仅影响第一人称；其他视角保留完整角色",L"Only affects first person; other views stay complete.",L"一人称にのみ適用。他の視点では全身を表示"},
    {L"隐藏头部时需保留身体跟转，关闭项暂不可选",L"Hidden head requires body turning; Off is unavailable.",L"頭部非表示中は身体の追従が必要です"},
    {L"两种跟随互斥；再次点击已选项可关闭",L"Choose one mode; click it again to turn follow off.",L"追従は1つ選択。再クリックでオフにできます"},
    {L"始终跟转",L"Always",L"常時追従"},
    {L"自适应",L"Adaptive",L"自動追従"},
    {L"自适应：平视自由跟转，低头停转；始终：持续跟转",L"Adaptive: free ahead, pause looking down. Always: follows all.",L"自動追従：正面は自由、下向き時は停止。常時：常に追従"},
    {L"视野 FOV：%d°",L"Field of view: %d°",L"視野角：%d°"},
    {L"视野 FOV：跟随游戏",L"Field of view: Game default",L"視野角：ゲーム設定"},
    {L"头部摇晃：%d%%",L"Head sway: %d%%",L"頭部の揺れ：%d%%"},
    {L"阈值跟转速度：%d°/秒",L"Threshold turn speed: %d°/s",L"しきい値追従速度：%d°/秒"},
    {L"阈值跟转速度：已关闭（站立不自动跟转）",L"Threshold turn: Off (no idle auto-turn)",L"しきい値追従：オフ（待機中は自動追従しない）"},
    {L"头部动作参数请在“动作跟随”页设置",L"Head animation settings are on the Motion tab.",L"頭部の動作設定は「動作追従」タブにあります"},
    {L"视角模式",L"View mode",L"視点モード"},
    {L"稳定视角",L"Stable",L"安定"},
    {L"随头视角",L"Head follow",L"頭部追従"},
    {L"完整随头视角",L"Full head follow",L"頭部完全追従"},
    {L"稳定头部锚点，鼠标自由观察",L"Stable head anchor with free mouse look.",L"頭部の位置を安定させ、マウスで自由に見回します"},
    {L"跟随头部俯仰，可叠加动作转向补偿",L"Head pitch follow; optional motion-turn compensation.",L"頭の上下に追従。動作の旋回補正も選択可能"},
    {L"鼠标或右摇杆自由转动，保留头部转动与翻滚",L"Mouse or right stick to look. Follows head rolls and flips.",L"マウス・右スティックで視点操作。頭の回転にも追従"},
    {L"隐藏头部开启时，使用已适配的稳定视角",L"Hiding the head uses the stable view.",L"頭部を非表示にすると安定した視点を使用します"},
    {L"关闭后恢复这里保存的动作跟随选择",L"Turn it off to restore your saved motion mode.",L"オフにすると保存済みの追従モードに戻ります"},
    {L"头部跟随平滑：%d%%",L"Head follow smoothing: %d%%",L"頭部追従の滑らかさ：%d%%"},
    {L"随头旋转幅度：%d%%",L"Head rotation: %d%%",L"頭部の回転量：%d%%"},
    {L"随头旋转幅度：0%（不叠加头部旋转）",L"Head rotation: 0% (no added head rotation)",L"頭部の回転量：0%（頭部の回転を加えない）"},
    {L"稳定视角保持鼠标方向，保留动画摇晃调节",L"Stable view keeps mouse direction and sway control.",L"安定モードでもマウス操作と揺れの調整は有効です"},
    {L"身体跟转方式在“第一人称”页设置",L"Body follow modes: First person tab.",L"身体の追従方法は「一人称」タブで設定"},
    {L"当前：隐藏头部联动 · 稳定视角",L"Current: Hidden head · Stable view",L"現在：頭部非表示・安定視点"},
    {L"游泳动作：自动跟随",L"Swimming: Automatic follow",L"水泳中：自動追従"},
    {L"当前：稳定视角",L"Current: Stable view",L"現在：安定視点"},
    {L"当前：%ls · 动作偏移 %d°",L"Current: %ls · Motion offset %d°",L"現在：%ls・動作のずれ %d°"},
    {L"等待头部校准；完整旋转请先站立",L"Waiting for head calibration; stand for full rotation.",L"頭部の調整待ち。全回転では先に立ってください"},
    {L"越肩方向",L"Shoulder side",L"肩越し視点の向き"},
    {L"左肩",L"Left",L"左肩"},
    {L"右肩（默认）",L"Right (default)",L"右肩（標準）"},
    {L"镜头高度：%+.1f cm",L"Camera height: %+.1f cm",L"カメラ高さ：%+.1f cm"},
    {L"低",L"Low",L"低"},
    {L"中",L"Middle",L"中"},
    {L"高",L"High",L"高"},
    {L"滚轮 / 手柄原版缩放操作：调整越肩远近",L"Use the game's wheel / gamepad zoom controls.",L"ホイール・ゲームパッドのズーム操作で距離を調整"},
    {L"整体降低至肩部附近；切换高度不改变远近",L"Lower shoulder-level framing; zoom stays unchanged.",L"肩付近の低めの構図。ズーム距離は維持"},
    {L"第一人称参数在另一页独立设置",L"First person settings are on their own tab.",L"一人称の設定は専用タブで個別に変更できます"},
    {L"战斗视角",L"Combat view",L"戦闘中の視点"},
    {L"进入战斗时恢复原版视角",L"Use game view in combat",L"戦闘中は標準の視点を使用"},
    {L"界面语言",L"Language",L"表示言語"},
    {L"视角切换热键",L"Camera hotkey",L"視点切替キー"},
    {L"请按组合键…",L"Press a key…",L"キーを押してください…"},
    {L"默认",L"Reset",L"標準"},
    {L"按键保留或与另一热键重复，请换一个",L"Reserved or duplicate shortcut. Choose another.",L"予約済み・重複キーです。別のキーを選んでください"},
    {L"支持 Ctrl / Shift / Alt；Esc 取消",L"Ctrl / Shift / Alt supported; Esc cancels.",L"Ctrl / Shift / Alt 対応。Esc で取消"},
    {L"手柄同键时，短按切视角，长按 0.6 秒打开设置",L"Same pad binding: tap to cycle, hold 0.6s for settings",L"パッド同一キー：短押しで視点切替、0.6秒長押しで設定"},
    {L"重置本页",L"Reset this page",L"このページをリセット"},
    {L"关闭后自动保存",L"Auto-save",L"閉じると保存"},
    {L"沉浸式 UI",L"Immersive HUD",L"没入型HUD"},
    {L"启用沉浸式 UI",L"Enable immersive HUD",L"没入型HUDを有効化"},
    {L"脱战隐藏延时：%d 秒",L"Hide delay after combat: %d s",L"戦闘終了後の非表示待機：%d 秒"},
    {L"图标缩放：%d%%",L"Icon scale: %d%%",L"アイコンサイズ：%d%%"},
    {L"游戏官方纯净模式：角色区随原版一起隐藏",L"Game Pure Mode: also hides the party controls.",L"ゲームの非表示モードではチーム表示も非表示"},
    {L"沉浸式 UI：脱战后隐藏战斗信息",L"Immersive HUD: hide combat information after combat",L"没入型HUD：戦闘終了後に戦闘情報を非表示"},
    {L"隐藏：血条、共鸣条和右下技能",L"Hidden: HP, resonance bar and skill buttons.",L"非表示：HP・共鳴ゲージ・スキルボタン"},
    {L"保留：小地图、任务和角色切换",L"Kept: minimap, quests and party controls.",L"保持：ミニマップ・任務・キャラクター切替"},
    {L"动态 FOV",L"Dynamic FOV",L"ダイナミックFOV"},
    {L"战斗时扩大视野，持续冲刺时增强速度感",L"Wider view in combat; speed effect during sprint.",L"戦闘で視野を拡大、ダッシュ中は速度感を強化"},
    {L"仅影响越肩视角；平缓变化，关闭后恢复",L"Shoulder only. Smooth changes; off restores game FOV.",L"肩越し視点のみ。滑らかに変化、オフで元に戻る"},
    {L"去除对话框",L"Hide dialogue box",L"会話ボックスを非表示"},
    {L"动态镜头",L"Dynamic camera",L"ダイナミックカメラ"},
    {L"不隐藏",L"Show HUD",L"非表示なし"},
    {L"隐藏部分 UI",L"Hide partial UI",L"一部を非表示"},
    {L"隐藏全部 UI",L"Hide all UI",L"すべて非表示"},
    {L"隐藏场景任务标记",L"Hide world markers",L"画面内の任務マークを隠す"},
    {L"仅脱战时隐藏",L"Only out of combat",L"非戦闘時のみ"},
    {L"标记开关保留左上任务；全部隐藏立即生效",L"Markers keep quest text. Hide all applies immediately.",L"マーク設定は任務欄を維持。全非表示は即時"},
    {L"启用",L"Enable",L"有効"},
    {L"居中",L"Center",L"中央"},
    {L"镜头解锁",L"Unlock camera",L"視点ロック解除"},
    {L"开启后可在部分锁定视角的场景中自由转动镜头",L"Allows free look in some camera-locked scenes.",L"一部の視点固定シーンで自由に見回せます"},
    {L"设置唤出热键",L"Settings hotkey",L"設定を開くキー"},
    {L"镜头远近：%d cm",L"Camera distance: %d cm",L"カメラ距離：%d cm"},
    {L"人物左右位置：%+d",L"Character position: %+d",L"キャラクター位置：%+d"},
    {L"左侧 ← 人物位置 → 右侧",L"Left ← Character position → Right",L"左 ← キャラ位置 → 右"},
    {L"动作补偿（随动作轻微转动镜头）",L"Motion compensation (follows action turns)",L"動作の補正（動作に合わせてカメラを旋回）"},
    {L"补偿待机、普攻及收招转向，结束后平顺回正",L"Follows idle and attack turns; eases back afterward.",L"待機・攻撃・終了動作の向きを補正します"},
    {L"身体跟转",L"Body turning",L"身体の追従"},
    {L"关闭",L"Off",L"オフ"},
    {L"动作补偿需开启“隐藏头部”",L"Motion compensation requires Hide head.",L"動作の補正には「頭部を非表示」が必要です"},
    {L"需先启用沉浸式 UI，下方选项保留原设置",L"Enable immersive HUD; saved choices are retained.",L"没入型HUDを有効にしてください。設定は保持"},
    {L"保留全部界面信息",L"Keep all interface information visible.",L"すべての情報を表示します"},
    {L"隐藏全部界面信息与场景标记",L"Hide all interface information and world markers.",L"場面マークを含むすべての情報を非表示"},
    {L"当前立即隐藏；启用脱战隐藏后可调延时",L"Hides immediately; enable out-of-combat for a delay.",L"即時非表示。非戦闘時のみを選ぶと遅延設定可"},
    {L"延时仅用于战斗 UI；场景标记独立控制",L"Delay affects combat HUD; markers are independent.",L"遅延は戦闘UIのみ。場面マークは個別に設定"},
    {L"头部摇晃：眼位稳定接管（已保存 %d%%）",L"Head sway: eye stabilization active (saved %d%%)",L"頭部の揺れ：目の位置安定化が有効（保存 %d%%）"},
    {L"随战斗与动作平滑调整构图",L"Smooth framing adjustments during combat and actions.",L"戦闘や動作に合わせて構図を滑らかに調整"},
    {L"跟随游戏",L"Game default",L"ゲーム設定"},
    {L"眼位",L"Eye position",L"目の位置"},
    {L"低",L"Low",L"低"},
    {L"中",L"Middle",L"中"},
    {L"高",L"High",L"高"},
    {L"隐藏头发：已开启",L"Hide hair: On",L"髪を非表示：オン"},
    {L"隐藏头发：未开启",L"Hide hair: Off",L"髪を非表示：オフ"},
    {L"自定义隐藏",L"Custom",L"個別設定"},
    {L"小地图",L"Minimap",L"ミニマップ"},
    {L"任务栏",L"Quests",L"任務欄"},
    {L"角色轮盘",L"Party wheel",L"キャラ切替"},
    {L"角色信息",L"Character info",L"キャラ情報"},
    {L"技能栏",L"Skills",L"スキル欄"},
    {L"网络延迟",L"Network latency",L"通信遅延"},
    {L"场景任务标记",L"World quest markers",L"任務マーク"},
    {L"对话框",L"Dialogue box",L"会話ボックス"},
    {L"体力条",L"Stamina bar",L"スタミナ"},
    {L"打开 UI 隐藏示意图（已选 %d/9）",L"Open HUD map (%d/9 hidden)",L"UI配置マップを開く（%d/9）"},
    {L"自定义 UI 隐藏示意图（点击模块切换）",L"Custom HUD Map (Click to toggle)",L"個別非表示マップ（クリックで切替）"},
    {L"亮青 = 隐藏   虚线 = 显示",L"Cyan = Hide   Dashed = Show",L"青 = 非表示   破線 = 表示"},
    {L"全程隐藏",L"Always hide",L"常に非表示"},
    {L"脱战时隐藏",L"Out of combat",L"非戦闘時に非表示"},
    {L"隐藏范围",L"Hide scope",L"非表示の範囲"},
    {L"隐藏项目",L"Hidden items",L"非表示の項目"},
    {L"圆点准星",L"Center dot",L"中心ドット"},
    {L"快捷构图微调（实时调左右/上下）",L"Quick framing adjust (live X / Y)",L"構図クイック調整（左右・上下）"},
    {L"手柄：按住 L1/LB + 十字键（自动断连轮盘/切人）",L"Gamepad: Hold L1/LB + D-Pad (blocks wheel/swap)",L"パッド：L1/LB + 十字キー（切替・ホイール無効）"},
    {L"键鼠：Alt + WASD 调位置，Alt + 滚轮调 FOV",L"KB/M: Alt + WASD pos, Alt + Wheel FOV",L"キーマウス：Alt+WASD 位置、Alt+ホイール FOV"},
    {L"手柄切换视角",L"Gamepad cycle view",L"パッド視点切替"},
    {L"第一人称动态体感",L"First-person immersion dynamics",L"一人称ダイナミック体感"},
    {L"滑翔/载具压弯微倾、冲刺动态 FOV、落地微沉与低头避领口",L"Glide/vehicle bank, sprint FOV, landing dip & look-down shift",L"滑空・乗物チルト、疾走FOV、着地沈み、下向き補正"},
    {L"待机动作补偿",L"Idle action comp.",L"待機動作補正"},
    {L"攻击动作补偿",L"Attack action comp.",L"攻撃動作補正"},
    {L"功能运行诊断",L"Feature Diagnostics",L"機能動作診断"},
    {L"查看详情",L"Details",L"詳細を見る"},
    {L"已检测项正常",L"Checked items OK",L"確認済み項目は正常"},
    {L"%d 项受阻",L"%d blocked",L"%d 件制限"},
    {L"有项目待验证",L"Pending checks",L"確認待ち"},
    {L"镜头输出",L"Camera output",L"カメラ出力"},
    {L"身体跟转",L"Body rotation",L"身体追従"},
    {L"视角辅助",L"View helper",L"視点補助"},
    {L"沉浸式 HUD",L"Immersive HUD",L"没入型 HUD"},
    {L"移动状态识别",L"Movement detection",L"移動状態の検出"},
    {L"正常",L"OK",L"正常"},
    {L"等待中",L"Waiting",L"待機中"},
    {L"受阻",L"Blocked",L"制限"},
    {L"飞行/载具动态追拍",L"Flight & vehicle dynamic chase",L"飛行・乗物ダイナミック追従"},
    {L"滑翔与载具弹性滞后、压弯滚转及速度拉扯（防晕3D可关）",L"Elastic lag, banking roll & speed pull in glide/vehicle",L"滑空・乗物の弾性追従とバンク傾斜・速度演出"},
    {L"启用第一人称视角",L"Enable first-person view",L"一人称視点を有効化"},
    {L"已关闭；无需重启，随时可开启（跳过头遮罩与朝向挂载）",L"Disabled; toggle anytime without restart (skips head/facing hooks)",L"無効中；再起動不要でいつでも有効化可（頭部・追従フック停止）"},
    {L"启用越肩视角",L"Enable over-the-shoulder view",L"肩越し視点を有効化"},
    {L"已关闭；无需重启，随时可开启（与第一人称同关时卸载相机钩子）",L"Disabled; toggle anytime (unhooks camera when 1st person is also off)",L"無効中；再起動不要（一人称もオフ時はカメラフックを解除）"},
    {L"已关闭",L"Disabled",L"オフ"},
    {L"翱翔动态镜头",L"Soaring camera",L"ウィングカメラ"},
    {L"翱翔强度：%d%%",L"Soaring intensity: %d%%",L"ウィング強度：%d%%"},
    {L"起飞展翼特写",L"Takeoff close-up",L"離陸演出"},
    {L"摩托赛车镜头",L"Motorcycle camera",L"バイクカメラ"},
    {L"摩托强度：%d%%",L"Motorcycle intensity: %d%%",L"バイク強度：%d%%"},
    {L"自动追尾回正",L"Auto chase recenter",L"自動追尾回正"},
    {L"隧凯动态镜头",L"Mecha camera",L"メカ動的カメラ"},
    {L"隧凯强度：%d%%",L"Mecha intensity: %d%%",L"メカ強度：%d%%"},
    {L"",L"",L""},
    {L"待机电影视角",L"Idle cinema",L"待機シネマ"},
    {L"%d秒",L"%ds",L"%d秒"},
    {L"感官与律动",L"Sensory & rhythm",L"感覚と歩調"},
    {L"人眼动态景深",L"Dynamic depth of field",L"自動被写界深度"},
    {L"高级调控",L"Advanced",L"詳細調整"},
    {L"镜头前后：%+.1f cm",L"Forward offset: %+.1f cm",L"前後位置：%+.1f cm"},
    {L"镜头上下：%+.1f cm",L"Vertical offset: %+.1f cm",L"上下位置：%+.1f cm"},
    {L"不切换",L"Keep view",L"維持"},
    {L"切至越肩",L"1st→Shoulder",L"肩越しへ"},
    {L"一称回原版",L"1st→Default",L"一人称戻す"},
    {L"全部回原版",L"All→Default",L"すべて戻す"},
    {L"战斗中保持当前视角，不自动切换",L"Keep your current camera view during combat.",L"戦闘中も現在の視点をそのまま維持します"},
    {L"第一人称进战切至越肩，手动切换后脱战保留所选视角",L"First person to shoulder. Manual changes persist.",L"戦闘開始時に一人称から肩越しへ。手動変更は維持"},
    {L"仅第一人称进战切回原版，战斗中仍可手动切换",L"Only first person switches to default. You can switch back.",L"戦闘開始時に一人称のみ標準へ。手動変更も可能"},
    {L"进战切回原版，手动切换后脱战保留所选视角",L"Switch to default on entry. Manual changes persist.",L"戦闘開始時に標準へ。手動変更は戦闘後も維持"},
    {L"呼吸与步伐律动：%d%%",L"Breathing & stride: %d%%",L"呼吸と歩調：%d%%"},
    {L"呼吸与步伐律动：关闭",L"Breathing & stride: Off",L"呼吸と歩調：オフ"},
    {L"注视近处人物或物体时柔和虚化背景，低头看自身自动清晰",L"Softens background when focusing nearby; clears when looking down.",L"近くの対象に焦点を合わせて背景をぼかし、下向き時は鮮明に"},
    {L"运行日志位于游戏目录 WuWaCamera.log",L"Runtime log: WuWaCamera.log in the game folder.",L"動作ログはゲームフォルダ内の WuWaCamera.log に保存"},
    {L"听觉跟随视角",L"Audio follows camera",L"視点に合わせて聴取位置を移動"},
    {L"视角畸变修正",L"Lens correction",L"視野の歪み補正"},
    {L"广角边缘防拉伸并同步对齐局内标点，拖动可实时调节强度",L"Reduces wide-FOV edge stretch & aligns world markers; drag to tune.",L"広角端の引き伸ばしを抑えマーカー位置も補正。ドラッグで強さを調整"},
    {L"DLSS 5 NR 使用 Present，畸变修正已暂停。可尝试",L"Correction paused for DLSS 5 NR (Present). Try",L"DLSS 5 NR が Present のため歪み補正を一時停止中。変更候補"},
    {L"畸变修正等待渲染检查",L"Waiting for render check",L"歪み補正は描画確認待ちです"},
    {L"自适应",L"Adaptive",L"自動追従"},
    {L"平视自由跟转；低头看身体停转（开阈值跟转可超限缓转）",L"Full follow ahead; pauses looking down (threshold optional).",L"正面は自由追従、下向き時は停止（しきい値で超過追従）"},
    {L"头部遮罩",L"Head mask",L"頭部マスク"},
    {L"沉浸式 UI 快捷键",L"Immersive HUD shortcuts",L"没入型 HUD ショートカット"},
    {L"长按显示 5 秒",L"Hold: show 5s",L"長押しで5秒表示"},
    {L"隐藏全部 UI",L"Hide all HUD (toggle)",L"すべての HUD を隠す"},
    {L"点击录入键盘快捷键，Esc 取消",L"Click to bind a key, Esc cancels",L"クリックでキー設定、Esc で取消"},
    {L"手柄短按 L1 + L3 切换视角",L"Tap L1 + L3 to cycle view",L"パッドで L1 + L3 短押しで視点切替"},
    {L"手柄短按 L1 + R3 显示 5 秒 UI，长按 0.6 秒切换隐藏全部 UI",L"Tap L1 + R3 to show UI for 5s; hold 0.6s to toggle hiding all UI",L"パッドで L1 + R3 短押しで 5 秒 UI 表示、0.6 秒長押しで全 UI 非表示切替"},
    {L"手柄使用 L1 / R1 切页  方向键移动选项  ×确认  ○返回",L"Pad: L1/R1 tabs  D-pad move options  × confirm  ○ back",L"パッド：L1/R1 タブ切替 方向キーで項目移動 × 決定 ○ 戻る"},
    {L"手柄短按 LB + LS 切换视角",L"Tap LB + LS to cycle view",L"パッドで LB + LS 短押しで視点切替"},
    {L"手柄使用 LB / RB 切页  方向键移动选项  A确认  B返回",L"Pad: LB/RB tabs  D-pad move options  A confirm  B back",L"パッド：LB/RB タブ切替 方向キーで項目移動 A 決定 B 戻る"},
    {L"手柄短按 LB + RS 显示 5 秒 UI，长按 0.6 秒切换隐藏全部 UI",L"Tap LB + RS to show UI for 5s; hold 0.6s to toggle hiding all UI",L"パッドで LB + RS 短押しで 5 秒 UI 表示、0.6 秒長押しで全 UI 非表示切替"},
    {L"界面显示比例：%d%%",L"Panel scale: %d%%",L"パネル表示倍率：%d%%"},
    {L"手柄长按 0.6 秒 %ls 唤出设置",L"Hold %ls for 0.6s to open settings",L"パッドで %ls を 0.6 秒長押しで設定"},
}};
inline const wchar_t* diagnostic_zh(std::string_view code){
    if(code=="RUNTIME_IDENTITY_MISMATCH")return L"运行库版本未通过校验";
    if(code=="ASSEMBLY_IDENTITY_MISMATCH")return L"游戏程序集版本未通过校验";
    if(code=="ASSEMBLY_SET_CHANGED_OR_DUPLICATE")return L"游戏程序集已更换或重复加载";
    if(code=="ORIGINAL_VIEW")return L"当前使用游戏原视角";
    if(code=="FIRST_PERSON_WRITTEN")return L"第一人称镜头已写入";
    if(code=="SHOULDER_WRITTEN")return L"越肩镜头已写入";
    if(code=="STOCK_FALLBACK")return L"暂时回到游戏原视角";
    if(code=="TRANSITION")return L"正在切换视角";
    if(code=="NO_RECENT_MAIN_VIEW")return L"近期未收到主画面更新";
    if(code=="WAITING_FOR_MAIN_VIEW")return L"等待首次镜头输出";
    if(code=="MASK_APPLIED")return L"当前角色已收到遮罩绘制确认";
    if(code=="MASK_MISSING")return L"当前角色持续缺少遮罩绘制确认";
    if(code=="MASK_WAIT")return L"等待当前角色绘制";
    if(code=="MASK_OFF")return L"当前视角未请求隐藏头部";
    if(code=="BODY_ROTATION_WRITTEN")return L"近 5 秒内有身体转向写入";
    if(code=="WAITING_FOR_BODY_ROTATION")return L"近 5 秒无写入，请在第一人称转向后查看";
    if(code=="VIEW_WRITTEN")return L"近 5 秒内有第一人称视角写入";
    if(code=="WAITING_FOR_VIEW_WRITE")return L"近 5 秒无写入，请进入第一人称后查看";
    if(code=="WAITING_FOR_HUD_TICK")return L"等待 HUD 运行回报";
    if(code=="HUD_STOPPED_CAMERA_UNCHANGED")return L"HUD 运行出错，镜头独立运行";
    if(code=="EXPLORATION")return L"探索中，HUD 已执行隐藏";
    if(code=="COMBAT")return L"战斗中，HUD 正在更新";
    if(code=="HUD_VISIBLE")return L"HUD 正在更新，当前可见";
    if(code=="GROUND_MOVEMENT")return L"已识别地面移动";
    if(code=="DIVING_CUSTOM_18")return L"已识别潜水";
    if(code=="SWIMMING_ENUM_MAPPING")return L"已识别水面游泳";
    if(code=="CLIMBING_CUSTOM_ENUM_MAPPING")return L"已识别攀爬";
    if(code=="OTHER_MOVEMENT_CURRENT_HEAD")return L"已读取其他移动状态";
    if(code=="CUSTOM_ENUM_UNVERIFIED"||code=="ACTION_CUSTOM_ENUM_UNVERIFIED")return L"自定义动作校验未通过，潜水和攀爬暂停";
    if(code=="ACTION_ENUM_OUT_OF_PROFILE")return L"当前动作编号尚未适配";
    if(code=="ACTION_MOVEMENT_CODE_UNVERIFIED"||code=="ACTION_ACCESSOR_OR_MOVEMENT_TYPE_UNVERIFIED")return L"当前移动组件未通过校验";
    if(code=="WAITING_FOR_MOVEMENT")return L"等待角色动作采样";
    if(code=="DISABLED_BY_USER")return L"已在设置中关闭";
    return nullptr;
}
inline const wchar_t* get(Id id,int language){
    if(language<3)return entries[static_cast<size_t>(id)][std::max(language,0)];
    const auto index=std::clamp(language-3,0,2);
    switch(id){
    case Id::dot_crosshair:return std::array{L"중앙 점",L"Точка прицела",L"圓點準星"}[index];
    case Id::shoulder_quick_adjust:return std::array{L"빠른 구도 미세 조정 (좌우/상하)",L"Быстрая настройка ракурса (X/Y)",L"快捷構圖微調（即時調左右/上下）"}[index];
    case Id::shoulder_quick_hint:return std::array{L"게임패드: L1/LB + 십자키 (휠/교체 차단)",L"Геймпад: L1/LB + крестовина (без смены)",L"手把：按住 L1/LB + 十字鍵（自動斷連輪盤/切人）"}[index];
    case Id::shoulder_quick_hint2:return std::array{L"키보드: Alt + WASD 위치 · Alt + 휠 FOV",L"Клавиатура: Alt + WASD поз., Alt + колесо FOV",L"鍵鼠：Alt + WASD 調位置，Alt + 滾輪調 FOV"}[index];
    case Id::gamepad_cycle:return std::array{L"게임패드 시점 전환",L"Смена вида с геймпада",L"手把切換視角"}[index];
    case Id::fp_dynamics:return std::array{L"1인칭 다이내믹 체감",L"Динамика от 1-го лица",L"第一人稱動態體感"}[index];
    case Id::fp_dynamics_help:return std::array{L"활강/탈것 기울기, 질주 FOV, 착지 반동 및 아래 시선 보정",L"Наклон в полёте/транспорте, FOV бега, посадка и взгляд вниз",L"滑翔/載具壓彎微傾、衝刺動態 FOV、落地微沉與低頭避領口"}[index];
    case Id::idle_compensation:return std::array{L"대기 동작 보정",L"Комп. ожидания",L"待機動作補償"}[index];
    case Id::attack_compensation:return std::array{L"공격 동작 보정",L"Комп. атаки",L"攻擊動作補償"}[index];
    case Id::diag_mask:return std::array{L"머리 마스크",L"Маска головы",L"頭部遮罩"}[index];
    case Id::diag_title:return std::array{L"기능 동작 진단",L"Диагностика функций",L"功能運行診斷"}[index];
    case Id::diag_open:return std::array{L"상세 보기",L"Подробнее",L"查看詳情"}[index];
    case Id::diag_all_ok:return std::array{L"모두 정상",L"Всё в норме",L"全部正常"}[index];
    case Id::diag_blocked:return std::array{L"%d개 제한",L"Сбоев: %d",L"%d 項受阻"}[index];
    case Id::diag_waiting:return std::array{L"게임 초기화 대기",L"Ожидание игры",L"等待遊戲初始化"}[index];
    case Id::diag_sec_base:return std::array{L"기본 시점 및 마스크",L"Базовый вид и маска",L"基礎視角與遮罩"}[index];
    case Id::diag_sec_facing:return std::array{L"몸 회전 및 동작 샘플링",L"Поворот тела и сигналы",L"身體跟轉與動作採樣"}[index];
    case Id::diag_sec_view:return std::array{L"어깨 너머 및 빠른 줌",L"Вид из-за плеча и зум",L"越肩視角與快捷縮放"}[index];
    case Id::diag_sec_hud:return std::array{L"몰입형 HUD",L"Иммерсивный HUD",L"沉浸式 HUD"}[index];
    case Id::diag_sec_action:return std::array{L"동작 보정 및 환경 회피",L"Компенсация и уклонение",L"動作補償與動態避障"}[index];
    case Id::diag_status_ok:return std::array{L"정상",L"ОК",L"正常"}[index];
    case Id::diag_status_wait:return std::array{L"대기 중",L"Ожидание",L"等待中"}[index];
    case Id::diag_status_blocked:return std::array{L"제한됨",L"Сбой",L"受阻"}[index];
    case Id::flight_dynamic_chase:return std::array{L"비행·탈것 다이내믹 추적",L"Динамика полёта и транспорта",L"飛行/載具動態追拍"}[index];
    case Id::flight_dynamic_chase_help:return std::array{L"활강·탈것 탄성 지연, 뱅킹 롤 및 속도감 연출",L"Инерция, крен на виражах и динамика скорости",L"滑翔與載具彈性滯後、壓彎滾轉及速度拉扯（防暈3D可關）"}[index];
    case Id::fp_module_title:return std::array{L"1인칭 시점 사용",L"Включить вид от 1-го лица",L"啟用第一人稱視角"}[index];
    case Id::fp_module_off_help:return std::array{L"꺼짐 · 재시작 없이 언제든 켜기 가능 (머리/회전 훅 생략)",L"Выкл.; можно включить без перезапуска (хуки 1-го лица сняты)",L"已關閉；無需重啟，隨時可開啟（跳過頭遮罩與朝向掛載）"}[index];
    case Id::shoulder_module_title:return std::array{L"어깨 너머 시점 사용",L"Включить вид из-за плеча",L"啟用越肩視角"}[index];
    case Id::shoulder_module_off_help:return std::array{L"꺼짐 · 1인칭도 함께 끄면 카메라 훅을 완전히 해제합니다",L"Выкл.; при отключённом 1-м лице хуки камеры полностью сняты",L"已關閉；無需重啟，隨時可開啟（與第一人稱同關時卸載相機鉤子）"}[index];
    case Id::diag_status_off:return std::array{L"꺼짐",L"Выкл.",L"已關閉"}[index];
    case Id::soaring_camera:return std::array{L"활공 날개 카메라",L"Камера полёта",L"翱翔動態鏡頭"}[index];
    case Id::soaring_intensity:return std::array{L"활공 강도: %d%%",L"Интенсивность полёта: %d%%",L"翱翔強度：%d%%"}[index];
    case Id::soaring_takeoff_shot:return std::array{L"이륙 클로즈업",L"План взлёта",L"起飛展翼特寫"}[index];
    case Id::motorcycle_camera:return std::array{L"바이크 카메라",L"Камера мотоцикла",L"摩托賽車鏡頭"}[index];
    case Id::motorcycle_intensity:return std::array{L"바이크 강도: %d%%",L"Интенсивность мотоцикла: %d%%",L"摩托強度：%d%%"}[index];
    case Id::mecha_camera:return std::array{L"메카 카메라",L"Камера меха",L"隧凱動態鏡頭"}[index];
    case Id::mecha_intensity:return std::array{L"메카 강도: %d%%",L"Интенсивность меха: %d%%",L"隧凱強度：%d%%"}[index];
    case Id::motorcycle_auto_follow:return std::array{L"자동 후방 정렬",L"Автовозврат камеры",L"自動追尾回正"}[index];
    case Id::dynamic_camera_help:return std::array{L"",L"",L""}[index];
    case Id::shoulder_idle_cinema:return std::array{L"대기 시네마",L"Кино в простое",L"待機電影視角"}[index];
    case Id::shoulder_idle_delay_short:return std::array{L"%d초",L"%dс",L"%d秒"}[index];
    case Id::fp_sensory:return std::array{L"감각·리듬",L"Восприятие",L"感官與律動"}[index];
    case Id::fp_autofocus:return std::array{L"자동 심도",L"Автофокус DoF",L"人眼動態景深"}[index];
    case Id::eye_advanced:return std::array{L"고급 조절",L"Тонкая настр.",L"進階調控"}[index];
    case Id::eye_forward_cm:return std::array{L"앞뒤 위치: %+.1f cm",L"Спереди/сзади: %+.1f см",L"鏡頭前後：%+.1f 公分"}[index];
    case Id::eye_vertical_cm:return std::array{L"상하 위치: %+.1f cm",L"Выше/ниже: %+.1f см",L"鏡頭上下：%+.1f 公分"}[index];
    case Id::combat_off:return std::array{L"유지",L"Оставить",L"不切換"}[index];
    case Id::combat_fp_shoulder:return std::array{L"어깨로",L"За плечо",L"切至越肩"}[index];
    case Id::combat_fp_orig:return std::array{L"1인칭 복귀",L"1-е→обычн.",L"一稱回原版"}[index];
    case Id::combat_all_orig:return std::array{L"모두 복귀",L"Все→обычн.",L"全部回原版"}[index];
    case Id::combat_help_0:return std::array{L"전투 중 현재 시점을 그대로 유지합니다",L"Текущий вид сохраняется во время боя",L"戰鬥中保持目前視角，不自動切換"}[index];
    case Id::combat_help_1:return std::array{L"전투 시작 시 1인칭에서 어깨 너머로 전환. 수동 선택은 유지",L"Из первого лица за плечо. Ручной выбор сохраняется.",L"第一人稱進戰切至越肩，手動切換後脫戰保留所選視角"}[index];
    case Id::combat_help_2:return std::array{L"전투 시작 시 1인칭만 기본 시점으로 전환. 수동 전환 가능",L"Из первого лица в обычный вид. Можно сменить вручную.",L"僅第一人稱進戰切回原版，戰鬥中仍可手動切換"}[index];
    case Id::combat_help_3:return std::array{L"전투 시작 시 기본 시점으로 전환. 수동 선택은 유지",L"В начале боя обычный вид. Ручной выбор сохраняется.",L"進戰切回原版，手動切換後脫戰保留所選視角"}[index];
    case Id::fp_headbob:return std::array{L"호흡·걸음 리듬: %d%%",L"Дыхание и шаг: %d%%",L"呼吸與步伐律動：%d%%"}[index];
    case Id::fp_headbob_off:return std::array{L"호흡·걸음 리듬: 끔",L"Дыхание и шаг: выкл.",L"呼吸與步伐律動：關閉"}[index];
    case Id::fp_autofocus_help:return std::array{L"가까운 대상을 볼 때 배경을 흐리게, 아래를 보면 선명하게",L"Мягкое размытие фона вблизи; чётко при взгляде вниз",L"注視近處人物或物體時柔和虛化背景，低頭看自身自動清晰"}[index];
    case Id::diag_log_hint:return std::array{L"실행 로그: 게임 폴더의 WuWaCamera.log",L"Журнал работы: WuWaCamera.log в папке игры",L"運行日誌位於遊戲目錄 WuWaCamera.log"}[index];
    case Id::fp_listener:return std::array{L"시점에 맞춰 소리 듣기",L"Звук следует за камерой",L"聽覺跟隨視角"}[index];
    case Id::fp_distortion:return std::array{L"시야 왜곡 보정",L"Коррекция",L"視角畸變修正"}[index];
    case Id::fp_distortion_help:return std::array{L"광각 왜곡 완화 및 월드 마커 정렬 · 드래그로 강도 실시간 조절",L"Смягчает растяжение краёв и выравнивает метки; ползунок меняет силу",L"廣角邊緣防拉伸並同步對齊局內標點，拖動可即時調節強度"}[index];
    case Id::panini_paused:return std::array{L"DLSS 5 NR (Present)로 왜곡 보정 일시 중지. 권장 테스트",L"Коррекция на паузе из-за DLSS 5 NR (Present). Вариант",L"DLSS 5 NR 使用 Present，畸變修正已暫停。可嘗試"}[index];
    case Id::panini_checking:return std::array{L"왜곡 보정 렌더링 확인 대기 중",L"Ожидание проверки рендеринга",L"畸變修正等待渲染檢查"}[index];
    case Id::hud_always:return std::array{L"항상 숨김",L"Скрывать всегда",L"全程隱藏"}[index];
    case Id::hud_outcombat:return std::array{L"비전투 시 숨김",L"Вне боя",L"脫戰時隱藏"}[index];
    case Id::hud_scope:return std::array{L"숨김 범위",L"Что скрывать",L"隱藏範圍"}[index];
    case Id::hud_items:return std::array{L"숨길 항목",L"Скрываемые элементы",L"隱藏項目"}[index];
    case Id::eye_height:return std::array{L"눈높이",L"Высота глаз",L"眼位"}[index];
    case Id::eye_low:return std::array{L"낮음",L"Низкая",L"低"}[index];
    case Id::eye_middle:return std::array{L"중간",L"Средняя",L"中"}[index];
    case Id::eye_high:return std::array{L"높음",L"Высокая",L"高"}[index];
    case Id::hair_on:return std::array{L"머리카락 숨김: 켬",L"Скрытие волос: вкл.",L"隱藏頭髮：已開啟"}[index];
    case Id::hair_off:return std::array{L"머리카락 숨김: 끔",L"Скрытие волос: выкл.",L"隱藏頭髮：未開啟"}[index];
    case Id::hud_custom:return std::array{L"개별 숨김",L"Выборочно",L"自訂隱藏"}[index];
    case Id::hud_minimap:return std::array{L"미니맵",L"Мини-карта",L"小地圖"}[index];
    case Id::hud_quest:return std::array{L"퀘스트",L"Задания",L"任務欄"}[index];
    case Id::hud_party:return std::array{L"캐릭터 휠",L"Выбор персонажа",L"角色輪盤"}[index];
    case Id::hud_role:return std::array{L"캐릭터 정보",L"Информация героя",L"角色資訊"}[index];
    case Id::hud_skills:return std::array{L"스킬",L"Навыки",L"技能欄"}[index];
    case Id::hud_ping:return std::array{L"네트워크 지연",L"Задержка сети",L"網路延遲"}[index];
    case Id::hud_markers:return std::array{L"퀘스트 마커",L"Маркеры заданий",L"場景任務標記"}[index];
    case Id::hud_dialogue:return std::array{L"대화 상자",L"Окно диалога",L"對話框"}[index];
    case Id::hud_stamina:return std::array{L"스태미나",L"Выносливость",L"體力條"}[index];
    case Id::hud_open_map:return std::array{L"HUD 배치도 열기 (%d/9 숨김)",L"Открыть схему HUD (%d/9)",L"開啟介面隱藏示意圖（已選 %d/9）"}[index];
    case Id::hud_map_title:return std::array{L"사용자 지정 HUD 배치도 (클릭하여 전환)",L"Схема скрытия HUD (клик — переключить)",L"自訂介面隱藏示意圖（點擊模組切換）"}[index];
    case Id::hud_map_legend:return std::array{L"강조 = 숨김   점선 = 표시",L"Голубой = скрыть   Пунктир = показать",L"亮青 = 隱藏   虛線 = 顯示"}[index];
    case Id::title: return std::array{L"카메라 설정 · V1.3.5",L"Камера · V1.3.5",L"相機設定 · V1.3.5"}[index];
    case Id::game_default: return std::array{L"게임 기본값",L"Как в игре",L"跟隨遊戲"}[index];
    case Id::action_compensation: return std::array{L"동작 보정 (동작에 맞춰 시점 회전)",L"Компенсация (камера следует поворотам)",L"動作補償（隨動作輕微轉動鏡頭）"}[index];
    case Id::shake_overridden: return std::array{L"머리 흔들림: 눈 위치 안정화 중 (저장 %d%%)",L"Качание: %d%% (стабилизация глаз)",L"頭部晃動：眼位穩定接管（已儲存 %d%%）"}[index];
    case Id::action_compensation_help: return std::array{L"대기·공격·마무리 회전 보정 후 부드럽게 복귀",L"Повороты в ожидании и атаке; плавный возврат",L"補償待機、普攻及收招轉向，結束後平順回正"}[index];
    case Id::body_mode: return std::array{L"몸 회전",L"Поворот тела",L"身體跟轉"}[index];
    case Id::body_off: return std::array{L"끄기",L"Выкл.",L"關閉"}[index];
    case Id::linked: return std::array{L"머리 숨김 중에는 몸 회전을 유지합니다",L"При скрытой голове поворот тела обязателен",L"隱藏頭部時需保留身體跟轉，關閉項暫不可選"}[index];
    case Id::body_help: return std::array{L"적응형: 정면 자유, 하향 시 정지 · 항상: 계속 추종",L"Адаптивно: прямо свободно, вниз пауза. Всегда: постоянно",L"自適應：平視自由跟轉，低頭停轉；始終：持續跟轉"}[index];
    case Id::body_adaptive: return std::array{L"적응형",L"Адаптивно",L"自適應"}[index];
    case Id::body_adaptive_help: return std::array{L"정면 자유 추종 · 하향 시 정지 (임계값 시 초과 회전)",L"Прямо: слежение; вниз: пауза (или поворот по порогу)",L"平視自由跟轉；低頭看身體停轉（開閾值跟轉可超限緩轉）"}[index];
    case Id::need_head: return std::array{L"동작 보정에는 머리 숨기기가 필요합니다",L"Для компенсации скройте голову",L"動作補償需開啟「隱藏頭部」"}[index];
    case Id::need_hud: return std::array{L"몰입형 HUD를 켜세요. 저장된 설정은 유지됩니다",L"Включите HUD. Сохранённые настройки остаются",L"需先啟用沉浸式介面，下方選項保留原設定"}[index];
    case Id::hud_show_help: return std::array{L"모든 UI 정보 표시",L"Вся информация интерфейса видна",L"保留全部介面資訊"}[index];
    case Id::hud_all_help: return std::array{L"월드 마커를 포함한 모든 UI 숨김",L"Скрывать весь интерфейс и метки мира",L"隱藏全部介面資訊與場景標記"}[index];
    case Id::hud_immediate_help: return std::array{L"즉시 숨김 · 지연 설정은 비전투 숨김에서 사용",L"Скрытие сразу; задержка доступна вне боя",L"目前立即隱藏；啟用脫戰隱藏後可調延遲"}[index];
    case Id::hud_timed_help: return std::array{L"지연은 전투 UI에만 적용 · 월드 목표는 별도",L"Задержка для боевого HUD; метки отдельно",L"延遲僅用於戰鬥介面；場景標記獨立控制"}[index];
    case Id::close: return std::array{L"닫기 ×",L"Закрыть ×",L"關閉 ×"}[index];
    case Id::general: return std::array{L"일반",L"Общие",L"一般"}[index];
    case Id::first_person: return std::array{L"1인칭",L"От первого лица",L"第一人稱"}[index];
    case Id::shoulder: return std::array{L"어깨 너머",L"Через плечо",L"越肩"}[index];
    case Id::head_display: return std::array{L"1인칭 머리 표시",L"Голова в первом лице",L"第一人稱頭部顯示"}[index];
    case Id::hide_on: return std::array{L"머리 숨기기: 켜짐",L"Скрытие головы: вкл.",L"隱藏頭部：已開啟"}[index];
    case Id::hide_off: return std::array{L"머리 숨기기: 꺼짐",L"Скрытие головы: выкл.",L"隱藏頭部：未開啟"}[index];
    case Id::body_follow: return std::array{L"항상",L"Всегда",L"始終跟轉"}[index];
    case Id::view_limits: return std::array{L"적응형",L"Адаптивно",L"自適應"}[index];
    case Id::fov: return std::array{L"시야각: %d°",L"Поле зрения: %d°",L"視野角度：%d°"}[index];
    case Id::fov_game: return std::array{L"시야각: 게임 기본값",L"Поле зрения: как в игре",L"視野角度：跟隨遊戲"}[index];
    case Id::shake: return std::array{L"머리 흔들림: %d%%",L"Качание головы: %d%%",L"頭部晃動：%d%%"}[index];
    case Id::idle_turn_speed: return std::array{L"임계 회전 속도: %d°/초",L"Скорость поворота: %d°/с",L"閾值跟轉速度：%d°/秒"}[index];
    case Id::idle_turn_off: return std::array{L"임계 회전: 끔 (대기 중 자동 회전 안 함)",L"Поворот у порога: выкл. (без автоповорота)",L"閾值跟轉速度：已關閉（站立不自動跟轉）"}[index];
    case Id::view_mode: return std::array{L"시점 모드",L"Режим камеры",L"視角模式"}[index];
    case Id::stable: return std::array{L"안정",L"Стабильный",L"穩定視角"}[index];
    case Id::follow: return std::array{L"머리 추적",L"За головой",L"隨頭視角"}[index];
    case Id::full: return std::array{L"전체 머리 추적",L"Все движения",L"完整隨頭視角"}[index];
    case Id::stable_help: return std::array{L"머리 위치 안정화 · 자유 시점",L"Стабильная опора и свободный обзор",L"穩定頭部錨點，自由觀察"}[index];
    case Id::follow_help: return std::array{L"머리 상하 추적 · 동작 회전 보정 선택 가능",L"Наклоны головы и опциональная компенсация",L"跟隨頭部俯仰，可疊加動作轉向補償"}[index];
    case Id::full_help: return std::array{L"마우스나 오른쪽 스틱으로 시점 조작, 머리 회전도 반영",L"Обзор мышью или правым стиком с поворотами головы",L"滑鼠或右搖桿自由轉動，保留頭部轉動與翻滾"}[index];
    case Id::smoothing: return std::array{L"머리 추적 부드러움: %d%%",L"Сглаживание: %d%%",L"頭部跟隨平滑度：%d%%"}[index];
    case Id::amount: return std::array{L"머리 회전량: %d%%",L"Поворот головы: %d%%",L"隨頭旋轉幅度：%d%%"}[index];
    case Id::amount_zero: return std::array{L"머리 회전 없음",L"Без поворота головы",L"不疊加頭部旋轉"}[index];
    case Id::shoulder_side: return std::array{L"어깨 방향",L"Сторона камеры",L"越肩方向"}[index];
    case Id::left: return std::array{L"왼쪽 어깨",L"Слева",L"左肩"}[index];
    case Id::right: return std::array{L"오른쪽 어깨",L"Справа",L"右肩"}[index];
    case Id::center: return std::array{L"가운데",L"По центру",L"置中"}[index];
    case Id::shoulder_height: return std::array{L"카메라 높이: %+.1f cm",L"Высота камеры: %+.1f см",L"鏡頭高度：%+.1f 公分"}[index];
    case Id::low_height: return std::array{L"낮음",L"Низко",L"低"}[index];
    case Id::middle_height: return std::array{L"중간",L"Средне",L"中"}[index];
    case Id::high_height: return std::array{L"높음",L"Высоко",L"高"}[index];
    case Id::zoom_help: return std::array{L"휠 또는 게임패드로 거리 조절",L"Колесо или геймпад меняют дистанцию",L"使用滾輪或遊戲手把調整距離"}[index];
    case Id::language: return std::array{L"표시 언어",L"Язык интерфейса",L"介面語言"}[index];
    case Id::shortcut: return std::array{L"시점 전환 키",L"Смена вида",L"視角切換快捷鍵"}[index];
    case Id::settings_shortcut: return std::array{L"설정 열기 키",L"Открыть настройки",L"開啟設定快捷鍵"}[index];
    case Id::record: return std::array{L"키를 누르세요…",L"Нажмите клавишу…",L"請按組合鍵…"}[index];
    case Id::default_key: return std::array{L"기본값",L"Сброс",L"預設"}[index];
    case Id::invalid_key: return std::array{L"사용 중이거나 예약된 키입니다",L"Клавиша занята или зарезервирована",L"按鍵已使用或保留，請更換"}[index];
    case Id::record_help: return std::array{L"Ctrl / Shift / Alt 지원, Esc 취소",L"Ctrl / Shift / Alt, Esc для отмены",L"支援 Ctrl / Shift / Alt，Esc 取消"}[index];
    case Id::shortcut_help: return std::array{L"같은 패드 버튼: 짧게 눌러 시점 전환, 0.6초 길게 눌러 설정",L"Одна кнопка: смена вида, удержание 0,6 с — настройки",L"手把同鍵時，短按切視角，長按 0.6 秒開啟設定"}[index];
    case Id::reset: return std::array{L"이 페이지 초기화",L"Сбросить страницу",L"重設本頁"}[index];
    case Id::save: return std::array{L"자동 저장",L"Автосохранение",L"自動儲存"}[index];
    case Id::hud: return std::array{L"몰입형 HUD",L"Иммерсивный интерфейс",L"沉浸式介面"}[index];
    case Id::hud_delay: return std::array{L"전투 종료 후 숨김: %d초",L"Задержка после боя: %d с",L"脫戰隱藏延遲：%d 秒"}[index];
    case Id::hud_scale: return std::array{L"아이콘 크기: %d%%",L"Размер значков: %d%%",L"圖示縮放：%d%%"}[index];
    case Id::plot_clean_ui: return std::array{L"대화 상자 숨기기",L"Скрыть рамку диалога",L"移除對話框"}[index];
    case Id::battle_toggle: return std::array{L"전투 중 기본 시점 사용",L"Обычная камера в бою",L"進入戰鬥時恢復原版視角"}[index];
    case Id::action_camera: return std::array{L"동적 카메라",L"Динамическая камера",L"動態鏡頭"}[index];
    case Id::action_camera_help: return std::array{L"전투와 동작에 맞춰 구도를 부드럽게 조정",L"Плавная композиция в бою и при действиях",L"隨戰鬥與動作平滑調整構圖"}[index];
    case Id::hud_none: return std::array{L"표시",L"Показать",L"不隱藏"}[index];
    case Id::hud_partial: return std::array{L"일부 숨김",L"Скрыть часть",L"隱藏部分介面"}[index];
    case Id::hud_all: return std::array{L"모두 숨김",L"Скрыть всё",L"隱藏全部介面"}[index];
    case Id::hud_guidance: return std::array{L"월드 목표 숨기기",L"Скрыть метки мира",L"隱藏場景任務標記"}[index];
    case Id::hud_timing: return std::array{L"비전투 시에만 숨김",L"Только вне боя",L"僅脫戰時隱藏"}[index];
    case Id::hud_enable: return std::array{L"켜기",L"Включить",L"啟用"}[index];
    case Id::shoulder_distance: return std::array{L"카메라 거리: %d cm",L"Дистанция: %d см",L"鏡頭距離：%d 公分"}[index];
    case Id::shoulder_position: return std::array{L"캐릭터 위치: %+d",L"Положение героя: %+d",L"角色左右位置：%+d"}[index];
    case Id::composition_help: return std::array{L"왼쪽 ← 캐릭터 위치 → 오른쪽",L"Влево ← Положение героя → вправо",L"左側 ← 角色位置 → 右側"}[index];
    case Id::motion: return std::array{L"동작 추적",L"Движение",L"動作跟隨"}[index];
    case Id::first_only: return std::array{L"1인칭에만 적용 · 다른 시점은 전체 표시",L"Только от 1-го лица; остальные виды полные",L"僅影響第一人稱；其他視角保留完整角色"}[index];
    case Id::independent: return std::array{L"한 모드 선택 · 다시 클릭하면 끔",L"Выберите один режим; повторный клик выключит",L"兩種跟隨互斥；再次點擊已選項可關閉"}[index];
    case Id::motion_page: return std::array{L"머리 동작 설정은 '동작 추적' 탭에 있습니다",L"Настройки движений головы во вкладке «Движение»",L"頭部動作參數請在「動作跟隨」頁設定"}[index];
    case Id::head_stable: return std::array{L"머리 숨김 시 안정 시점을 사용합니다",L"При скрытии головы используется стабильный вид",L"隱藏頭部開啟時，使用已適配的穩定視角"}[index];
    case Id::head_restore: return std::array{L"끄면 저장된 동작 추적 모드로 복원됩니다",L"Выключение вернёт сохранённый режим движения",L"關閉後恢復此處儲存的動作跟隨選擇"}[index];
    case Id::stable_mouse: return std::array{L"안정 시점은 마우스 방향과 흔들림 조절을 유지",L"Стабильный вид сохраняет обзор мышью и качание",L"穩定視角保持滑鼠方向，保留動畫晃動調節"}[index];
    case Id::first_page: return std::array{L"몸 회전 설정은 '1인칭' 탭에 있습니다",L"Поворот тела настраивается во вкладке «1-е лицо»",L"身體跟轉方式在「第一人稱」頁設定"}[index];
    case Id::linked_status: return std::array{L"현재: 머리 숨김 연동 · 안정 시점",L"Сейчас: скрытие головы · стабильный вид",L"目前：隱藏頭部聯動 · 穩定視角"}[index];
    case Id::swim_status: return std::array{L"수영 동작: 자동 추적",L"Плавание: автосопровождение",L"游泳動作：自動跟隨"}[index];
    case Id::stable_status: return std::array{L"현재: 안정 시점",L"Сейчас: стабильный вид",L"目前：穩定視角"}[index];
    case Id::offset_status: return std::array{L"현재: %ls · 동작 오프셋 %d°",L"Сейчас: %ls · смещение %d°",L"目前：%ls · 動作偏移 %d°"}[index];
    case Id::waiting: return std::array{L"머리 보정 대기 중 · 전체 회전은 먼저 서 주세요",L"Ожидание калибровки головы; встаньте для полного обзора",L"等待頭部校準；完整旋轉請先站立"}[index];
    case Id::height_help: return std::array{L"어깨 높이 구도 · 높이 변경 시 거리는 유지",L"Ракурс у плеча; дистанция не меняется",L"整體降低至肩部附近；切換高度不改變遠近"}[index];
    case Id::separate_first: return std::array{L"1인칭 설정은 별도 탭에서 관리합니다",L"Параметры 1-го лица на отдельной вкладке",L"第一人稱參數在另一頁獨立設定"}[index];
    case Id::battle: return std::array{L"전투 시점",L"Боевая камера",L"戰鬥視角"}[index];
    case Id::hud_toggle: return std::array{L"몰입형 HUD 켜기",L"Включить иммерсивный HUD",L"啟用沉浸式介面"}[index];
    case Id::hud_help: return std::array{L"게임 순수 모드: 캐릭터 슬롯도 함께 숨김",L"Чистый режим игры: скрывает и панель отряда",L"遊戲官方純淨模式：角色區隨原版一起隱藏"}[index];
    case Id::hud_auto_hide: return std::array{L"몰입형 HUD: 비전투 시 전투 정보 숨김",L"Иммерсивный HUD: скрывать боевые элементы вне боя",L"沉浸式介面：脫戰後隱藏戰鬥資訊"}[index];
    case Id::hud_hidden_help: return std::array{L"숨김: 체력·공명 게이지 및 우측 하단 스킬",L"Скрыто: HP, шкала резонанса и навыки",L"隱藏：血條、共鳴條和右下技能"}[index];
    case Id::hud_kept_help: return std::array{L"유지: 미니맵·퀘스트 및 캐릭터 전환",L"Остаётся: мини-карта, задания и отряд",L"保留：小地圖、任務和角色切換"}[index];
    case Id::hud_independent: return std::array{L"마커 숨김 시 퀘스트 유지 · 모두 숨김은 즉시 적용",L"Метки не скрывают задания; «Скрыть всё» сразу",L"標記開關保留左上任務；全部隱藏立即生效"}[index];
    case Id::hud_shortcuts: return std::array{L"몰입형 UI 단축키",L"Горячие клавиши иммерсивного HUD",L"沉浸式 UI 快捷鍵"}[index];
    case Id::hud_shortcut_reveal: return std::array{L"길게 눌러 5초 표시",L"Зажать: HUD на 5 с",L"長按顯示 5 秒"}[index];
    case Id::hud_shortcut_hide: return std::array{L"모든 HUD 숨기기 (전환)",L"Скрыть весь HUD",L"隱藏全部 UI"}[index];
    case Id::hud_shortcut_help: return std::array{L"클릭하여 키 지정, Esc로 취소",L"Нажмите для назначения, Esc — отмена",L"點擊錄入鍵盤快捷鍵，Esc 取消"}[index];
    case Id::ps_camera: return std::array{L"패드 L1 + L3 짧게 눌러 시점 전환",L"Короткое нажатие L1 + L3 — смена вида",L"手把短按 L1 + L3 切換視角"}[index];
    case Id::ps_hud: return std::array{L"패드 L1 + R3 짧게 눌러 UI 5초 표시, 0.6초 길게 눌러 전체 UI 숨김 전환",L"Короткое нажатие L1 + R3 — показать UI на 5 с; удержание 0,6 с — скрыть/показать весь UI",L"手把短按 L1 + R3 顯示 5 秒 UI，長按 0.6 秒切換隱藏全部 UI"}[index];
    case Id::ps_nav: return std::array{L"패드 L1/R1로 탭 전환   방향키로 항목 이동   × 확인   ○ 뒤로",L"Геймпад: L1/R1 вкладки  крестовина выбор  × ок  ○ назад",L"手把使用 L1 / R1 切頁  方向鍵移動選項  ×確認  ○返回"}[index];
    case Id::xb_camera: return std::array{L"패드 LB + LS 짧게 눌러 시점 전환",L"Короткое нажатие LB + LS — смена вида",L"手把短按 LB + LS 切換視角"}[index];
    case Id::xb_nav: return std::array{L"패드 LB/RB로 탭 전환   방향키로 항목 이동   A 확인   B 뒤로",L"Геймпад: LB/RB вкладки  крестовина выбор  A ок  B назад",L"手把使用 LB / RB 切頁  方向鍵移動選項  A確認  B返回"}[index];
    case Id::xb_hud: return std::array{L"패드 LB + RS 짧게 눌러 UI 5초 표시, 0.6초 길게 눌러 전체 UI 숨김 전환",L"Короткое нажатие LB + RS — показать UI на 5 с; удержание 0,6 с — скрыть/показать весь UI",L"手把短按 LB + RS 顯示 5 秒 UI，長按 0.6 秒切換隱藏全部 UI"}[index];
    case Id::dynamic_fov: return std::array{L"다이내믹 FOV",L"Динамический FOV",L"動態 FOV"}[index];
    case Id::dynamic_fov_help: return std::array{L"전투 시 시야 확대 · 질주 시 속도감 강화",L"Шире обзор в бою; эффект скорости при беге",L"戰鬥時擴大視野，持續衝刺時增強速度感"}[index];
    case Id::dynamic_fov_scope: return std::array{L"어깨 너머 전용 · 부드럽게 변화, 끄면 복원",L"Только через плечо; плавный переход, выкл. — сброс",L"僅影響越肩視角；平緩變化，關閉後恢復"}[index];
    case Id::free_look: return std::array{L"카메라 잠금 해제",L"Свободная камера",L"鏡頭解鎖"}[index];
    case Id::free_look_help: return std::array{L"일부 시점 고정 장면에서 자유롭게 회전 가능",L"Свободный обзор в части сцен с фиксацией камеры",L"開啟後可在部分鎖定視角的場景中自由轉動鏡頭"}[index];
    case Id::ui_scale: return std::array{L"패널 표시 배율: %d%%",L"Масштаб панели: %d%%",L"介面顯示比例：%d%%"}[index];
    case Id::settings_pad_hint: return std::array{L"패드로 %ls 0.6초 길게 눌러 설정",L"Удерживайте %ls 0,6 с — настройки",L"手把長按 0.6 秒 %ls 喚出設定"}[index];
    default:return entries[static_cast<size_t>(id)][1];
    }
}
}
