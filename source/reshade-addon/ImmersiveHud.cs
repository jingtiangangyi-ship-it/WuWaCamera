using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;

namespace WuWaCamera {
    public static class ImmersiveHud {
        private const BindingFlags All = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly;
        private const int SubReason = 30;
        private static readonly string[] CombatChildren = { "RoleState", "BossState", "HeadState", "PartState", "DamageView" };
        private struct AccessKey : IEquatable<AccessKey> {
            public Type Type;
            public string Name;
            public int Count;
            public AccessKey(Type type, string name, int count) { Type=type; Name=name; Count=count; }
            public bool Equals(AccessKey other) { return Type==other.Type && Name==other.Name && Count==other.Count; }
            public override bool Equals(object other) { return other is AccessKey && Equals((AccessKey)other); }
            public override int GetHashCode() { unchecked { return (Type.GetHashCode()*397 ^ Name.GetHashCode())*397 ^ Count; } }
        }
        private static readonly Dictionary<AccessKey, MethodInfo> Methods = new Dictionary<AccessKey, MethodInfo>();
        private static readonly Dictionary<AccessKey, MemberInfo> Members = new Dictionary<AccessKey, MemberInfo>();
        private static readonly Dictionary<AccessKey, object> Enums = new Dictionary<AccessKey, object>();
        private static readonly Dictionary<AccessKey, Func<object, bool>> BoolCalls = new Dictionary<AccessKey, Func<object, bool>>();
        private static readonly Dictionary<AccessKey, Action<object, bool>> BoolSetters = new Dictionary<AccessKey, Action<object, bool>>();
        private static readonly Dictionary<AccessKey, Func<object, float>> FloatCalls = new Dictionary<AccessKey, Func<object, float>>();
        private static readonly Dictionary<AccessKey, Action<object, float>> FloatSetters = new Dictionary<AccessKey, Action<object, float>>();
        private static readonly Dictionary<AccessKey, Func<object, object>> ObjCalls = new Dictionary<AccessKey, Func<object, object>>();
        private static readonly Dictionary<AccessKey, Func<object, float>> FloatMembers = new Dictionary<AccessKey, Func<object, float>>();
        private static readonly object[] NoArguments = new object[0];
        private static readonly int[] GamepadDecorations = { 9, 15, 20 };
        private static readonly Dictionary<object, Layout> Layouts = new Dictionary<object, Layout>(new IdentityComparer());
        private static readonly List<string> Hidden = new List<string>();
        private static readonly Dictionary<object, float> SkillAlphas = new Dictionary<object, float>(new IdentityComparer());
        private static readonly Dictionary<object, float> CornerAlphas = new Dictionary<object, float>(new IdentityComparer());
        private static readonly Dictionary<object, float> PlotAlphas = new Dictionary<object, float>(new IdentityComparer());
        private static readonly Dictionary<object, bool> PlotRoots = new Dictionary<object, bool>(new IdentityComparer());
        private static readonly int[] PlotButtons = { 0, 2, 18, 33 };
        private static readonly int[] PlotDecorations = { 11, 14, 15, 16, 19, 20, 53 };
        private static readonly string[] DialogueViews = { "PlotView", "PlotSubtitleView" };
        private static readonly List<object> DialogueRoots = new List<object>();
        private static Type navigationManager,navigationLogic;
        private static int plotHotkeysHidden;
        private static bool plotCleanEnabled;
        private sealed class FadeAlpha { public float Base, Applied; public bool Restore; }
        private static readonly Dictionary<object, FadeAlpha> FadeAlphas = new Dictionary<object, FadeAlpha>(new IdentityComparer());
        private static readonly Dictionary<object, bool> TouchedFades = new Dictionary<object, bool>(new IdentityComparer());
        private static readonly Dictionary<IntPtr,bool> ProtectedRoots=new Dictionary<IntPtr,bool>();
        private static readonly List<object> StaleFades=new List<object>();
        private static readonly int[] HudUnits={0,1,2,3};
        private static float hudOpacity = 1;
        private static float extendedOpacity=1,guidanceOpacity=1,skillOpacity=1,partyOpacity=1,customOpacity=1,staminaOpacity=1;
        private static int customMask;
        private static int hideMode;
        private const int CinematicHide=1<<27;
        private static float cinemaOpacity=1;
        private static double cinemaTime=-1;
        private static object cinemaNativeRoot;
        private static bool hideGuidance;
        private static object miniMapRoot,miniMapContentRoot,trackingRoot,missionRoot;
        private static readonly List<object> OwnedItems = new List<object>();
        private static readonly List<object> OwnedKeys = new List<object>();
        private static readonly List<object> SkillKeys = new List<object>();
        private static readonly Dictionary<object, string> KeyBindings = new Dictionary<object, string>(new IdentityComparer());
        private static readonly Dictionary<object, object> VisualCenters = new Dictionary<object, object>(new IdentityComparer());
        private static readonly Dictionary<object,bool> FixedGlyphs = new Dictionary<object,bool>(new IdentityComparer());
        private static readonly int[] SkillTypes = { 9, 6, 8, 7 };
        // Motorcycle action slots: drift, nitro, jump, dismount, exploration tool.
        private static readonly int[] MotorcycleSkillTypes = { 1, 5, 6, 8, 7 };
        private const int MotorcycleJumpType = 6;
        private const string MotorcycleAlternateJumpAction = "载具子弹跳1";
        private const float SkillSpacing = 88f, SkillRowSpacing = 112f;
        private struct SkillControl {
            public object Item;
            public int Type, Slot, DesktopOrder;
            public string Action;
        }
        private static readonly List<SkillControl> SkillControls = new List<SkillControl>();
        private static readonly List<object> SkillRow = new List<object>();
        private static readonly Dictionary<string,bool> SkillActions = new Dictionary<string,bool>(StringComparer.Ordinal);
        private static readonly Dictionary<object,bool> LaidOutSkills = new Dictionary<object,bool>(new IdentityComparer());
        private static Type lgui, multiKey, actionKey, rendering,uiItem;
        private static object teamFrame, skillFrame, wheelGraphic, wheelKey, wheelTexture, dpadGraphic, dpadTexture, motorcycleAlternateJumpKey;
        private static int skillsBound;
        private static float wheelDiameter = 100f;
        private static Type uiManager, uiLayer, battleModel, skillButtonModel, formationController, info, childType, reasonType, vector, vector2;
        private static string[] nativeChildren;
        private static object view, data;
        private static object observedRoot,observedFormation,observedSkills;
        private static int thread, teamItems, wheelItems, errors;
        private static bool bound, stopped, clockReady, wasFighting, inFight, gamepad, combatHidden;
        private static double stoppedAt, formationWaitAt;
        private static bool formationWaiting, formationOverride;
        private static double idleStart, lastTime, nextReport;
        private static string stage = "DISABLED", lastError = "";
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int SettingsQuery();
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate long TimeQuery();
        private static SettingsQuery settingsQuery;
        private static TimeQuery timeQuery;
        private static Action<object,float> original;
        private static Action<object,bool> originalVisibility;
        [StructLayout(LayoutKind.Sequential)]
        public struct Vec3D { public double X, Y, Z; }
        [StructLayout(LayoutKind.Sequential)]
        public struct Vec2F { public float X, Y; }
        private delegate bool OriginalProjectWorldD(object player, ref Vec3D worldPosition, ref Vec2F screenPosition, bool bPlayerViewportRelative);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate ulong WorldProjectSeqQuery();
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int WorldProjectQuery(double x, double y, double z, int width, int height, out float screenX, out float screenY);
        private static OriginalProjectWorldD originalProjectWorldD;
        private static WorldProjectSeqQuery worldProjectSeq;
        private static WorldProjectQuery worldProject;
        private static long dProjectCalls, dProjectRewrites, dProjectBehind, dProjectPassthrough;
        private static string dProjectError = "";
        [ThreadStatic] private static ulong cachedProjectSeq;
        [ThreadStatic] private static object cachedProjectPlayer;
        [ThreadStatic] private static bool cachedProjectValid;
        [ThreadStatic] private static double cachedOriginX, cachedOriginY, cachedOriginZ;
        [ThreadStatic] private static int cachedViewW, cachedViewH;
        [ThreadStatic] private static Type cachedProjectGlobal, cachedProjectBattleModel;
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate int LockProjection(double x, double y, double z, int width, int height, out double screenX, out double screenY);
        private static LockProjection lockProjection;
        private static Action<object,float> originalLockTick;
        private static bool lockProjectionFailed;
        private static int lockTicks, lockVisible, lockAnchors, lockWrites;
        private static string lockError = "";
        private static Action<object,float> originalTracked;
        private static Action<object> originalGrapple;
        private static int trackedWrites, grappleWrites;
        private static string trackedError="", grappleError="";
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int StrengthLayoutQuery(int width, int height, out float x, out float y, out float scale);
        private static StrengthLayoutQuery strengthLayoutQuery;
        private static Action<object,float> originalStrength;
        private static int strengthWrites, strengthLastMode;
        private static float strengthCurX, strengthCurY;
        private static bool strengthPosReady;
        private static string strengthError="";
        private static object strengthRoot;
        private static Layout strengthSaved;
        private static bool strengthOwned;
        private static readonly Dictionary<object, FadeAlpha> StrengthAlphas = new Dictionary<object, FadeAlpha>(new IdentityComparer());

        private static void RestoreStrengthAlpha(object root) {
            FadeAlpha alpha;
            if (root == null || !StrengthAlphas.TryGetValue(root, out alpha)) return;
            try {
                if (Valid(root)) {
                    float cur = LocalAlpha(root);
                    float target = alpha.Base > 0.001f ? alpha.Base : 1f;
                    if (Math.Abs(cur - alpha.Applied) < 0.00001f || cur < target) SetLocalAlpha(root, target);
                }
            } catch { }
            StrengthAlphas.Remove(root);
        }
        private static void RestoreStrengthAlphas() {
            if (StrengthAlphas.Count == 0) return;
            foreach (object item in new List<object>(StrengthAlphas.Keys)) RestoreStrengthAlpha(item);
            StrengthAlphas.Clear();
        }

        private static Delegate OriginalWorldUiTick(IntPtr trampoline, bool withDelta) {
            Type[] arguments=withDelta ? new Type[]{typeof(object),typeof(float)} : new Type[]{typeof(object)};
            DynamicMethod method = new DynamicMethod("WuWaOriginalWorldUiTick", typeof(void), arguments, typeof(ImmersiveHud), true);
            ILGenerator il = method.GetILGenerator();
            il.Emit(OpCodes.Ldarg_0);
            if(withDelta)il.Emit(OpCodes.Ldarg_1);
            il.Emit(OpCodes.Ldc_I8, trampoline.ToInt64());
            il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli, CallingConventions.Standard, typeof(void), arguments, null);
            il.Emit(OpCodes.Ret);
            return method.CreateDelegate(withDelta ? typeof(Action<object,float>) : typeof(Action<object>));
        }
        public static void SetWorldProjection(IntPtr trampoline, IntPtr seqQuery, IntPtr projectQuery) {
            Type[] arguments = new Type[] { typeof(object), typeof(Vec3D).MakeByRefType(), typeof(Vec2F).MakeByRefType(), typeof(bool) };
            DynamicMethod method = new DynamicMethod("WuWaOriginalProjectWorldD", typeof(bool), arguments, typeof(ImmersiveHud), true);
            ILGenerator il = method.GetILGenerator();
            il.Emit(OpCodes.Ldarg_0);
            il.Emit(OpCodes.Ldarg_1);
            il.Emit(OpCodes.Ldarg_2);
            il.Emit(OpCodes.Ldarg_3);
            il.Emit(OpCodes.Ldc_I8, trampoline.ToInt64());
            il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli, CallingConventions.Standard, typeof(bool), arguments, null);
            il.Emit(OpCodes.Ret);
            originalProjectWorldD = (OriginalProjectWorldD)method.CreateDelegate(typeof(OriginalProjectWorldD));
            worldProjectSeq = (WorldProjectSeqQuery)Marshal.GetDelegateForFunctionPointer(seqQuery, typeof(WorldProjectSeqQuery));
            worldProject = (WorldProjectQuery)Marshal.GetDelegateForFunctionPointer(projectQuery, typeof(WorldProjectQuery));
        }
        private static bool EnsureProjectTypes() {
            if (cachedProjectGlobal != null && cachedProjectBattleModel != null) return true;
            Assembly game = null;
            foreach (Assembly a in ManagedCompatibility.Assemblies) {
                if (a != null && a.GetName().Name == "Aki.Game") { game = a; break; }
            }
            if (game == null) return false;
            cachedProjectGlobal = game.GetType("CSharpScript.Game.Global", false);
            cachedProjectBattleModel = game.GetType("CSharpScript.Game.Module.BattleUi.BattleUiModel", false);
            return cachedProjectGlobal != null && cachedProjectBattleModel != null;
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static bool ProjectWorldToScreenHook(object player, ref Vec3D worldPosition, ref Vec2F screenPosition, bool bPlayerViewportRelative) {
            dProjectCalls++;
            if (player == null || worldProjectSeq == null || worldProject == null || dProjectError.Length != 0) {
                dProjectPassthrough++;
                return originalProjectWorldD(player, ref worldPosition, ref screenPosition, bPlayerViewportRelative);
            }
            if (thread != 0 && Thread.CurrentThread.ManagedThreadId != thread) {
                dProjectPassthrough++;
                return originalProjectWorldD(player, ref worldPosition, ref screenPosition, bPlayerViewportRelative);
            }
            try {
                ulong seq = worldProjectSeq();
                if (seq == 0) {
                    dProjectPassthrough++;
                    return originalProjectWorldD(player, ref worldPosition, ref screenPosition, bPlayerViewportRelative);
                }
                if (seq != cachedProjectSeq || !ReferenceEquals(player, cachedProjectPlayer)) {
                    cachedProjectSeq = seq;
                    cachedProjectPlayer = player;
                    cachedProjectValid = false;
                    if (EnsureProjectTypes()) {
                        object controller = Read(cachedProjectGlobal, "CharacterController");
                        if (ReferenceEquals(player, controller)) {
                            object model = Instance(cachedProjectBattleModel);
                            int vw = model == null ? 0 : (int)Read(model, "ViewportSizeX");
                            int vh = model == null ? 0 : (int)Read(model, "ViewportSizeY");
                            if (vw > 0 && vh > 0) {
                                object actor = Call(player, "K2_GetPawn") ?? player;
                                object dLoc = Call(actor, "D_K2_GetActorLocation");
                                object lLoc = Call(actor, "K2_GetActorLocation");
                                if (dLoc != null && lLoc != null) {
                                    cachedOriginX = Axis(dLoc, "X") - Axis(lLoc, "X");
                                    cachedOriginY = Axis(dLoc, "Y") - Axis(lLoc, "Y");
                                    cachedOriginZ = Axis(dLoc, "Z") - Axis(lLoc, "Z");
                                    cachedViewW = vw;
                                    cachedViewH = vh;
                                    cachedProjectValid = true;
                                }
                            }
                        }
                    }
                }
                if (!cachedProjectValid) {
                    dProjectPassthrough++;
                    return originalProjectWorldD(player, ref worldPosition, ref screenPosition, bPlayerViewportRelative);
                }
                float sx, sy;
                int status = worldProject(
                    worldPosition.X - cachedOriginX,
                    worldPosition.Y - cachedOriginY,
                    worldPosition.Z - cachedOriginZ,
                    cachedViewW, cachedViewH, out sx, out sy);
                if (status == 1) {
                    screenPosition.X = sx;
                    screenPosition.Y = sy;
                    dProjectRewrites++;
                    return true;
                }
                if (status == -1) {
                    screenPosition.X = 0f;
                    screenPosition.Y = 0f;
                    dProjectBehind++;
                    return false;
                }
            } catch (Exception error) {
                error = error.InnerException ?? error;
                dProjectError = error.GetType().Name + ": " + error.Message;
            }
            dProjectPassthrough++;
            return originalProjectWorldD(player, ref worldPosition, ref screenPosition, bPlayerViewportRelative);
        }
        public static void SetLockProjection(IntPtr trampoline, IntPtr projection) {
            originalLockTick = (Action<object,float>)OriginalWorldUiTick(trampoline,true);
            lockProjection = (LockProjection)Marshal.GetDelegateForFunctionPointer(projection, typeof(LockProjection));
        }
        public static void SetTrackedOriginal(IntPtr trampoline) {
            originalTracked=(Action<object,float>)OriginalWorldUiTick(trampoline,true);
        }
        public static void SetGrappleOriginal(IntPtr trampoline) {
            originalGrapple=(Action<object>)OriginalWorldUiTick(trampoline,false);
        }
        public static void SetStrengthOriginal(IntPtr trampoline, IntPtr layoutQuery) {
            originalStrength=(Action<object,float>)OriginalWorldUiTick(trampoline,true);
            strengthLayoutQuery=(StrengthLayoutQuery)Marshal.GetDelegateForFunctionPointer(layoutQuery,typeof(StrengthLayoutQuery));
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static void StrengthTick(object unit, float delta) {
            originalStrength(unit, delta);
            if (unit == null) return;
            try {
                object root = Root(unit);
                if (!Valid(root)) return;
                bool hudOn = settingsQuery != null && (settingsQuery() & 1) != 0;
                if (!hudOn) {
                    RestoreStrengthAlphas();
                    staminaOpacity = 1f;
                }
                if (strengthError.Length != 0) return;
                if (!ReferenceEquals(strengthRoot, root)) {
                    RestoreStrengthLayout();
                    RestoreStrengthAlpha(strengthRoot);
                    strengthRoot = root;
                    strengthPosReady = false;
                }
                if (hudOn && staminaOpacity < 1f) {
                    float currentAlpha = LocalAlpha(root);
                    FadeAlpha alpha;
                    if (!StrengthAlphas.TryGetValue(root, out alpha)) {
                        if (currentAlpha > 0.001f) {
                            alpha = new FadeAlpha { Base = currentAlpha, Applied = currentAlpha };
                            StrengthAlphas.Add(root, alpha);
                        }
                    } else if (Math.Abs(currentAlpha - alpha.Applied) >= 0.00001f && currentAlpha > 0.001f) {
                        alpha.Base = currentAlpha;
                    }
                    if (alpha != null) {
                        SetLocalAlpha(root, alpha.Base * staminaOpacity);
                        alpha.Applied = LocalAlpha(root);
                    }
                } else if (StrengthAlphas.Count != 0) {
                    RestoreStrengthAlphas();
                }
                float tx = 0f, ty = 0f, targetScale = 1f;
                int mode = 0;
                if (strengthLayoutQuery != null) {
                    int bw = 1920, bh = 1080;
                    if (view != null && Valid(Root(view))) {
                        float w = Number(Root(view), "GetWidth"), h = Number(Root(view), "GetHeight");
                        if (w > 100f && h > 100f) { bw = (int)Math.Round(w); bh = (int)Math.Round(h); }
                    } else if (uiLayer != null) {
                        object layer = Instance(uiLayer);
                        object layerRoot = layer == null ? null : Read(layer, "UiRootItem");
                        if (Valid(layerRoot)) {
                            float w = Number(layerRoot, "GetWidth"), h = Number(layerRoot, "GetHeight");
                            if (w > 100f && h > 100f) { bw = (int)Math.Round(w); bh = (int)Math.Round(h); }
                        }
                    }
                    mode = strengthLayoutQuery(bw, bh, out tx, out ty, out targetScale);
                }
                if (mode != 0 && !float.IsNaN(tx) && !float.IsInfinity(tx) && !float.IsNaN(ty) && !float.IsInfinity(ty) &&
                    !float.IsNaN(targetScale) && !float.IsInfinity(targetScale) && targetScale > 0.05f && targetScale < 5f) {
                    if (strengthSaved == null) {
                        object s = Read(root, "RelativeScale3D");
                        strengthSaved = new Layout {
                            Item = root,
                            Scale = s,
                            Pivot = Call(root, "GetPivot"),
                            Horizontal = Call(root, "GetAnchorHAlign"),
                            Vertical = Call(root, "GetAnchorVAlign"),
                            X = Number(root, "GetAnchorOffsetX"),
                            Y = Number(root, "GetAnchorOffsetY"),
                            ScaleX = Coord(s, "X"),
                            ScaleY = Coord(s, "Y"),
                            ScaleZ = Coord(s, "Z")
                        };
                    }
                    strengthOwned = true;
                    Type v2Type = vector2 ?? strengthSaved.Pivot.GetType();
                    Type v3Type = vector ?? strengthSaved.Scale.GetType();
                    if (!strengthPosReady || strengthLastMode != mode || mode == 1 || delta <= 0f || delta > 0.25f ||
                        float.IsNaN(strengthCurX) || float.IsInfinity(strengthCurX) || float.IsNaN(strengthCurY) || float.IsInfinity(strengthCurY)) {
                        strengthCurX = tx; strengthCurY = ty; strengthPosReady = true;
                    } else {
                        float alpha = (float)(1.0 - Math.Exp(-delta * 16.0));
                        strengthCurX += (tx - strengthCurX) * alpha;
                        strengthCurY += (ty - strengthCurY) * alpha;
                    }
                    strengthLastMode = mode;
                    MethodInfo hm = Method(root.GetType(), "SetAnchorHAlign", 1);
                    MethodInfo vm = Method(root.GetType(), "SetAnchorVAlign", 1);
                    if (Call(root, "GetAnchorHAlign").ToString() != "Center") hm.Invoke(root, new object[] { EnumValue(hm.GetParameters()[0].ParameterType, "Center") });
                    if (Call(root, "GetAnchorVAlign").ToString() != "Middle") vm.Invoke(root, new object[] { EnumValue(vm.GetParameters()[0].ParameterType, "Middle") });
                    object pv = Call(root, "GetPivot");
                    if (Coord(pv, "X") != 0.5f || Coord(pv, "Y") != 0.5f) Call(root, "SetPivot", Activator.CreateInstance(v2Type, new object[] { 0.5f, 0.5f }));
                    SetNumber(root, "AnchorOffsetX", strengthCurX);
                    SetNumber(root, "AnchorOffsetY", strengthCurY);
                    float sx = strengthSaved.ScaleX * targetScale, sy = strengthSaved.ScaleY * targetScale, sz = strengthSaved.ScaleZ * targetScale;
                    object curScale = Read(root, "RelativeScale3D");
                    if (sx != Coord(curScale, "X") || sy != Coord(curScale, "Y") || sz != Coord(curScale, "Z"))
                        Call(root, "SetUIRelativeScale3D", Activator.CreateInstance(v3Type, new object[] { sx, sy, sz }));
                    strengthWrites++;
                } else RestoreStrengthLayout();
            } catch (Exception error) {
                strengthError = (error.InnerException ?? error).Message;
                try { RestoreStrengthLayout(); } catch { }
                RestoreStrengthAlphas();
            }
        }
        private static void RestoreStrengthLayout() {
            Layout saved = strengthSaved;
            if (strengthOwned && saved != null && Valid(saved.Item)) {
                Call(saved.Item, "SetAnchorHAlign", saved.Horizontal);
                Call(saved.Item, "SetAnchorVAlign", saved.Vertical);
                Call(saved.Item, "SetPivot", saved.Pivot);
                SetNumber(saved.Item, "AnchorOffsetX", saved.X);
                SetNumber(saved.Item, "AnchorOffsetY", saved.Y);
                Call(saved.Item, "SetUIRelativeScale3D", saved.Scale);
            }
            strengthSaved = null;
            strengthOwned = strengthPosReady = false;
            strengthLastMode = 0;
        }
        private static double Axis(object vector, string axis) { return Convert.ToDouble(Read(vector,axis)); }
        private static bool ProjectWorldUi(Assembly game, object model, object world, out double x, out double y) {
            x=y=0;
            if(model==null||world==null)return false;
            object controller=Read(game.GetType("CSharpScript.Game.Global",true),"CharacterController");
            object pawn=controller==null?null:Call(controller,"K2_GetPawn");
            if(pawn==null)return false;
            object origin=Call(pawn,"D_K2_GetActorLocation");
            return lockProjection(Axis(world,"X")-Axis(origin,"X"),Axis(world,"Y")-Axis(origin,"Y"),
                Axis(world,"Z")-Axis(origin,"Z"),(int)Read(model,"ViewportSizeX"),(int)Read(model,"ViewportSizeY"),out x,out y)!=0;
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static void TrackedTick(object mark,float delta) {
            originalTracked(mark,delta);
            if(trackedError.Length!=0)return;
            try {
                if(!(bool)Read(mark,"InRange"))return;
                object root=Root(mark);
                if(!Valid(root)||!(bool)Call(root,"IsUIActiveInHierarchy"))return;
                Assembly game=mark.GetType().Assembly;
                object model=Instance(game.GetType("CSharpScript.Game.Module.BattleUi.BattleUiModel",true));
                object world=Call(Read(mark,"TempTrackPosition"),"ToUeVector",false);
                double x,y;
                if(!ProjectWorldUi(game,model,world,out x,out y))return;
                float scale=(float)Read(model,"ScreenPositionScale");
                object offset=Read(model,"ScreenPositionOffset"), transport=Read(mark,"PointTransport");
                object screen=Activator.CreateInstance(Read(mark,"ScreenPosition").GetType());
                Call(screen,"Set",(x*scale+Axis(offset,"X"))*Axis(transport,"X"),(y*scale+Axis(offset,"Y"))*Axis(transport,"Y"));
                if(!(bool)Call(mark,"ClampToEllipse",screen,true))return;
                Call(screen,"AdditionEqual",Read(game.GetType("TrackDefine",true),"center"));
                Call(root,"SetAnchorOffset",Call(screen,"ToUeVector2D",false));
                trackedWrites++;
            } catch(Exception error) { trackedError=(error.InnerException??error).Message; }
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static void GrappleTick(object mark) {
            originalGrapple(mark);
            if(grappleError.Length!=0)return;
            try {
                if(!(bool)Read(mark,"MakerEnabled"))return;
                object root=Root(mark);
                if(!Valid(root)||!(bool)Call(root,"IsUIActiveInHierarchy"))return;
                Assembly game=mark.GetType().Assembly;
                object model=Instance(game.GetType("CSharpScript.Game.Module.BattleUi.BattleUiModel",true));
                double x,y;
                if(!ProjectWorldUi(game,model,Read(mark,"TargetLocation"),out x,out y))return;
                object layer=Instance(game.GetType("CSharpScript.Game.Ui.UiLayer",true));
                object scaler=Call(Read(layer,"UiRootItem"),"GetCanvasScaler");
                MethodInfo convert=Method(scaler.GetType(),"ConvertPositionFromViewportToLGUICanvas",1);
                object pixel=Activator.CreateInstance(convert.ReturnType,new object[]{(float)x,(float)y});
                object canvas=convert.Invoke(scaler,new object[]{pixel});
                Call(mark,"SetPosition",canvas);
                grappleWrites++;
            } catch(Exception error) { grappleError=(error.InnerException??error).Message; }
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        public static void LockTick(object handle, float delta) {
            originalLockTick(handle, delta);
            lockTicks++;
            if (lockProjectionFailed) return;
            try {
                if ((bool)Read(handle, "IsLoading")) return;
                object unit = Read(handle, "LockCursorUnit");
                object root = Root(unit);
                if (!Valid(root) || !(bool)Call(root, "IsUIActiveInHierarchy")) return;
                lockVisible++;
                object world;
                Call(handle, "RefreshTargetInfo");
                try {
                    object target = Read(handle, "TmpTargetEntity");
                    if (target == null || (int)Read(target, "Id") != (int)Read(unit, "LockEntityId")) return;
                    world = Call(handle, "GetWorldLocation", target, Read(handle, "TmpTargetSocketName"));
                } finally {
                    Call(handle, "ClearTargetInfo");
                }
                if (world == null) return;
                lockAnchors++;
                Assembly game = handle.GetType().Assembly;
                object model = Instance(game.GetType("CSharpScript.Game.Module.BattleUi.BattleUiModel", true));
                double x, y;
                if (!ProjectWorldUi(game,model,world,out x,out y)) return;
                float scale = (float)Read(model, "ScreenPositionScale");
                object offset = Read(model, "ScreenPositionOffset");
                object screen = Read(handle, "ScreenPos");
                Call(screen, "Set", x * scale + (double)Read(offset, "X"), -(y * scale + (double)Read(offset, "Y")));
                Call(root, "SetAnchorOffset", Call(screen, "ToUeVector2D", false));
                lockWrites++;
            } catch (Exception error) {
                lockProjectionFailed = true;
                error = error.InnerException ?? error;
                lockError = error.GetType().Name + ": " + error.Message;
            }
        }
        [ThreadStatic] private static bool applying;
        private static long beforeShowCalls;
        private static volatile string report = "{\"stage\":\"WAITING_FOR_HUD_TICK\"}";
        private static long calls;
        public static void Initialize(IntPtr settings, IntPtr time) {
            settingsQuery = (SettingsQuery)Marshal.GetDelegateForFunctionPointer(settings, typeof(SettingsQuery));
            timeQuery = (TimeQuery)Marshal.GetDelegateForFunctionPointer(time, typeof(TimeQuery));
        }
        public static void SetOriginal(IntPtr trampoline) {
            DynamicMethod method = new DynamicMethod("WuWaOriginalHudAfterTick", typeof(void), new Type[] { typeof(object), typeof(float) }, typeof(ImmersiveHud), true);
            ILGenerator il = method.GetILGenerator();
            il.Emit(OpCodes.Ldarg_0); il.Emit(OpCodes.Ldarg_1); il.Emit(OpCodes.Ldc_I8, trampoline.ToInt64()); il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli, CallingConventions.Standard, typeof(void), new Type[] { typeof(object), typeof(float) }, null);
            il.Emit(OpCodes.Ret);
            original = (Action<object,float>)method.CreateDelegate(typeof(Action<object,float>));
        }
        public static void SetOriginalVisibility(IntPtr trampoline) {
            DynamicMethod method = new DynamicMethod("WuWaOriginalUiVisibility",typeof(void),new Type[]{typeof(object),typeof(bool)},typeof(ImmersiveHud),true);
            ILGenerator il=method.GetILGenerator();
            il.Emit(OpCodes.Ldarg_0);il.Emit(OpCodes.Ldarg_1);il.Emit(OpCodes.Ldc_I8,trampoline.ToInt64());il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli,CallingConventions.Standard,typeof(void),new Type[]{typeof(object),typeof(bool)},null);il.Emit(OpCodes.Ret);
            originalVisibility=(Action<object,bool>)method.CreateDelegate(typeof(Action<object,bool>));
        }
        private static bool CustomPanel(object panel,int settings) {
            for(Type type=panel.GetType();type!=null;type=type.BaseType){
                string name=type.Name;
                if(name=="UidView"||name=="PositionPanel")return true;
                if((settings&(1<<15))!=0&&(name=="PlotView"||name=="PlotSubtitleView"||name=="PlotViewHud"||name=="PlotViewGiantSubtitle"||name=="ActivityGamePlayPlotView"||name=="EntitySequenceView"||name=="HotKeyItem"||name=="HotKeyComponent"))return true;
                if((settings&(1|CinematicHide))!=0&&(name=="BattleView"||name=="BattleChildViewPanel"||name=="BattleVisibleChildView"))return true;
            }
            return false;
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static void SetUiActive(object panel,bool visible) {
            if(visible&&!applying&&settingsQuery!=null&&timeQuery!=null){
                int settings=settingsQuery();
                if(CustomPanel(panel,settings)){beforeShowCalls++;TickCore(settings,timeQuery()/1000.0,panel);}
            }
            originalVisibility(panel,visible);
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static void AfterTick(object currentView, float delta) {
            original(currentView, delta);
            if (settingsQuery != null && timeQuery != null) Tick(settingsQuery(), timeQuery() / 1000.0);
        }
        public static string Report() {
            string current = report;
            return current.Substring(0, current.Length - 1) + ",\"compatibility\":\"" + Escape(CapabilityCompatibility.Report()) + "\",\"lock_ticks\":" + lockTicks +
                ",\"lock_visible\":" + lockVisible + ",\"lock_anchors\":" + lockAnchors +
                ",\"lock_writes\":" + lockWrites + ",\"lock_error\":\"" + Escape(lockError) +
                "\",\"tracked_writes\":" + trackedWrites + ",\"tracked_error\":\"" + Escape(trackedError) +
                "\",\"grapple_writes\":" + grappleWrites + ",\"grapple_error\":\"" + Escape(grappleError) +
                "\",\"strength_writes\":" + strengthWrites + ",\"strength_error\":\"" + Escape(strengthError) +
                "\",\"d_project_calls\":" + dProjectCalls + ",\"d_project_rewrites\":" + dProjectRewrites +
                ",\"d_project_behind\":" + dProjectBehind + ",\"d_project_passthrough\":" + dProjectPassthrough +
                ",\"d_project_error\":\"" + Escape(dProjectError) + "\"}";
        }

        private sealed class IdentityComparer : IEqualityComparer<object> {
            public new bool Equals(object a, object b) { return ReferenceEquals(a, b); }
            public int GetHashCode(object value) { return RuntimeHelpers.GetHashCode(value); }
        }
        private sealed class Layout {
            public object Item, Parent, Scale, Pivot, Horizontal, Vertical;
            public float ScaleX, ScaleY, ScaleZ;
            public float X, Y, Width, Height, StretchLeft, StretchRight, StretchTop, StretchBottom;
            public bool Active, PreserveNativeActive;
            public bool Navigation;
            public object NavigationParent;
        }
        private static object Read(object target, string name) {
            if (target == null) return null;
            Type type = target as Type ?? target.GetType();
            object instance = target is Type ? null : target;
            AccessKey key = new AccessKey(type, name, -1);
            MemberInfo member;
            if (Members.TryGetValue(key, out member)) {
                FieldInfo field = member as FieldInfo;
                return field != null ? field.GetValue(instance) : ((PropertyInfo)member).GetValue(instance, null);
            }
            for (Type t = type; t != null; t = t.BaseType) {
                FieldInfo f = t.GetField(name, All);
                if (f != null) { Members.Add(key, f); return f.GetValue(instance); }
                PropertyInfo p = t.GetProperty(name, All);
                if (p != null) { Members.Add(key, p); return p.GetValue(instance, null); }
            }
            throw new MissingMemberException(type.FullName, name);
        }
        private static MethodInfo Method(Type type, string name, int count) {
            AccessKey key = new AccessKey(type, name, count);
            MethodInfo result;
            if (Methods.TryGetValue(key, out result)) return result;
            for (Type t = type; t != null; t = t.BaseType) {
                foreach (MethodInfo m in t.GetMethods(All)) if (m.Name == name && m.GetParameters().Length == count) {
                    Methods.Add(key, m); return m;
                }
            }
            throw new MissingMethodException(type.FullName, name);
        }
        private static object Call(object target, string name, params object[] args) {
            return Method(target.GetType(), name, args.Length).Invoke(target, args);
        }
        private static object Call(object target, string name) {
            return Method(target.GetType(), name, 0).Invoke(target, NoArguments);
        }
        private static bool BoolCall(object target, string name) {
            Type type = target.GetType();
            AccessKey key = new AccessKey(type, name, 0);
            Func<object, bool> fn;
            if (!BoolCalls.TryGetValue(key, out fn)) {
                MethodInfo m = Method(type, name, 0);
                if (!m.IsStatic && !m.DeclaringType.IsValueType && m.ReturnType == typeof(bool)) {
                    DynamicMethod dm = new DynamicMethod("WuWaB0_" + name, typeof(bool), new Type[] { typeof(object) }, typeof(ImmersiveHud), true);
                    ILGenerator il = dm.GetILGenerator();
                    il.Emit(OpCodes.Ldarg_0);
                    il.Emit(OpCodes.Castclass, m.DeclaringType);
                    il.Emit(m.IsVirtual ? OpCodes.Callvirt : OpCodes.Call, m);
                    il.Emit(OpCodes.Ret);
                    fn = (Func<object, bool>)dm.CreateDelegate(typeof(Func<object, bool>));
                }
                BoolCalls[key] = fn;
            }
            return fn != null ? fn(target) : (bool)Method(type, name, 0).Invoke(target, NoArguments);
        }
        private static void SetBoolCall(object target, string name, bool value) {
            Type type = target.GetType();
            AccessKey key = new AccessKey(type, name, 1);
            Action<object, bool> fn;
            if (!BoolSetters.TryGetValue(key, out fn)) {
                MethodInfo m = Method(type, name, 1);
                ParameterInfo[] ps = m.GetParameters();
                if (!m.IsStatic && !m.DeclaringType.IsValueType && m.ReturnType == typeof(void) && ps[0].ParameterType == typeof(bool)) {
                    DynamicMethod dm = new DynamicMethod("WuWaB1_" + name, typeof(void), new Type[] { typeof(object), typeof(bool) }, typeof(ImmersiveHud), true);
                    ILGenerator il = dm.GetILGenerator();
                    il.Emit(OpCodes.Ldarg_0);
                    il.Emit(OpCodes.Castclass, m.DeclaringType);
                    il.Emit(OpCodes.Ldarg_1);
                    il.Emit(m.IsVirtual ? OpCodes.Callvirt : OpCodes.Call, m);
                    il.Emit(OpCodes.Ret);
                    fn = (Action<object, bool>)dm.CreateDelegate(typeof(Action<object, bool>));
                }
                BoolSetters[key] = fn;
            }
            if (fn != null) fn(target, value); else Method(type, name, 1).Invoke(target, new object[] { value });
        }
        private static float FloatCall(object target, string name) {
            Type type = target.GetType();
            AccessKey key = new AccessKey(type, name, 0);
            Func<object, float> fn;
            if (!FloatCalls.TryGetValue(key, out fn)) {
                MethodInfo m = Method(type, name, 0);
                if (!m.IsStatic && !m.DeclaringType.IsValueType && m.ReturnType == typeof(float)) {
                    DynamicMethod dm = new DynamicMethod("WuWaF0_" + name, typeof(float), new Type[] { typeof(object) }, typeof(ImmersiveHud), true);
                    ILGenerator il = dm.GetILGenerator();
                    il.Emit(OpCodes.Ldarg_0);
                    il.Emit(OpCodes.Castclass, m.DeclaringType);
                    il.Emit(m.IsVirtual ? OpCodes.Callvirt : OpCodes.Call, m);
                    il.Emit(OpCodes.Ret);
                    fn = (Func<object, float>)dm.CreateDelegate(typeof(Func<object, float>));
                }
                FloatCalls[key] = fn;
            }
            return fn != null ? fn(target) : Convert.ToSingle(Method(type, name, 0).Invoke(target, NoArguments));
        }
        private static void SetFloatCall(object target, string name, float value) {
            Type type = target.GetType();
            AccessKey key = new AccessKey(type, name, 1);
            Action<object, float> fn;
            if (!FloatSetters.TryGetValue(key, out fn)) {
                MethodInfo m = Method(type, name, 1);
                ParameterInfo[] ps = m.GetParameters();
                if (!m.IsStatic && !m.DeclaringType.IsValueType && m.ReturnType == typeof(void) && ps[0].ParameterType == typeof(float)) {
                    DynamicMethod dm = new DynamicMethod("WuWaF1_" + name, typeof(void), new Type[] { typeof(object), typeof(float) }, typeof(ImmersiveHud), true);
                    ILGenerator il = dm.GetILGenerator();
                    il.Emit(OpCodes.Ldarg_0);
                    il.Emit(OpCodes.Castclass, m.DeclaringType);
                    il.Emit(OpCodes.Ldarg_1);
                    il.Emit(m.IsVirtual ? OpCodes.Callvirt : OpCodes.Call, m);
                    il.Emit(OpCodes.Ret);
                    fn = (Action<object, float>)dm.CreateDelegate(typeof(Action<object, float>));
                }
                FloatSetters[key] = fn;
            }
            if (fn != null) fn(target, value); else Method(type, name, 1).Invoke(target, new object[] { value });
        }
        private static object ObjCall(object target, string name) {
            Type type = target.GetType();
            AccessKey key = new AccessKey(type, name, 0);
            Func<object, object> fn;
            if (!ObjCalls.TryGetValue(key, out fn)) {
                MethodInfo m = Method(type, name, 0);
                if (!m.IsStatic && !m.DeclaringType.IsValueType && !m.ReturnType.IsValueType && m.ReturnType != typeof(void)) {
                    DynamicMethod dm = new DynamicMethod("WuWaO0_" + name, typeof(object), new Type[] { typeof(object) }, typeof(ImmersiveHud), true);
                    ILGenerator il = dm.GetILGenerator();
                    il.Emit(OpCodes.Ldarg_0);
                    il.Emit(OpCodes.Castclass, m.DeclaringType);
                    il.Emit(m.IsVirtual ? OpCodes.Callvirt : OpCodes.Call, m);
                    il.Emit(OpCodes.Ret);
                    fn = (Func<object, object>)dm.CreateDelegate(typeof(Func<object, object>));
                }
                ObjCalls[key] = fn;
            }
            return fn != null ? fn(target) : Method(type, name, 0).Invoke(target, NoArguments);
        }
        private static float ReadFloat(object target, string name) {
            Type type = target.GetType();
            AccessKey key = new AccessKey(type, name, -2);
            Func<object, float> fn;
            if (!FloatMembers.TryGetValue(key, out fn)) {
                MemberInfo member = null;
                AccessKey mk = new AccessKey(type, name, -1);
                if (!Members.TryGetValue(mk, out member)) {
                    for (Type t = type; t != null; t = t.BaseType) {
                        FieldInfo f = t.GetField(name, All);
                        if (f != null) { member = f; Members[mk] = f; break; }
                        PropertyInfo p = t.GetProperty(name, All);
                        if (p != null) { member = p; Members[mk] = p; break; }
                    }
                }
                FieldInfo fi = member as FieldInfo;
                if (fi != null && !fi.IsStatic && fi.FieldType == typeof(float)) {
                    DynamicMethod dm = new DynamicMethod("WuWaRF_" + name, typeof(float), new Type[] { typeof(object) }, typeof(ImmersiveHud), true);
                    ILGenerator il = dm.GetILGenerator();
                    il.Emit(OpCodes.Ldarg_0);
                    il.Emit(fi.DeclaringType.IsValueType ? OpCodes.Unbox : OpCodes.Castclass, fi.DeclaringType);
                    il.Emit(OpCodes.Ldfld, fi);
                    il.Emit(OpCodes.Ret);
                    fn = (Func<object, float>)dm.CreateDelegate(typeof(Func<object, float>));
                } else {
                    PropertyInfo pi = member as PropertyInfo;
                    MethodInfo gm = pi != null ? pi.GetGetMethod(true) : null;
                    if (gm != null && !gm.IsStatic && !gm.DeclaringType.IsValueType && gm.ReturnType == typeof(float)) {
                        DynamicMethod dm = new DynamicMethod("WuWaRP_" + name, typeof(float), new Type[] { typeof(object) }, typeof(ImmersiveHud), true);
                        ILGenerator il = dm.GetILGenerator();
                        il.Emit(OpCodes.Ldarg_0);
                        il.Emit(OpCodes.Castclass, gm.DeclaringType);
                        il.Emit(gm.IsVirtual ? OpCodes.Callvirt : OpCodes.Call, gm);
                        il.Emit(OpCodes.Ret);
                        fn = (Func<object, float>)dm.CreateDelegate(typeof(Func<object, float>));
                    }
                }
                FloatMembers[key] = fn;
            }
            return fn != null ? fn(target) : Convert.ToSingle(Read(target, name));
        }
        private static object EnumValue(Type type, string name) {
            AccessKey key = new AccessKey(type, name, 0); object value;
            if (!Enums.TryGetValue(key, out value)) { value=Enum.Parse(type,name); Enums.Add(key,value); }
            return value;
        }
        private static object Instance(Type t) { return Read(t, "Instance"); }
        private static object Root(object panel) { return panel == null ? null : ObjCall(panel, "GetRootItem"); }
        private static bool Valid(object item) { return item != null && BoolCall(item, "IsValid"); }
        private static float Number(object item, string method) { return FloatCall(item, method); }
        private static object V2(float x, float y) { return Activator.CreateInstance(vector2, new object[] { x, y }); }
        private static object Scaled(object value, float scale) {
            return Activator.CreateInstance(vector, new object[] { Convert.ToSingle(Read(value, "X")) * scale, Convert.ToSingle(Read(value, "Y")) * scale, Convert.ToSingle(Read(value, "Z")) * scale });
        }
        private static void Bind() {
            ManagedCompatibility.Verify();
            Assembly game = null, engine = null, core = null;
            foreach (Assembly a in ManagedCompatibility.Assemblies) {
                if (a.GetName().Name == "Aki.Game") game = a;
                if (a.GetName().Name == "UnrealEngine") engine = a;
                if (a.GetName().Name == "Aki.Core") core = a;
            }
            if (game == null || engine == null || core == null) throw new InvalidOperationException("HUD assemblies not ready");
            uiManager = game.GetType("CSharpScript.Game.Ui.UiManager", true);
            navigationManager=game.GetType("CSharpScript.Game.Module.UiNavigation.UiNavigationViewManager",true);
            navigationLogic=game.GetType("CSharpScript.Game.Module.UiNavigation.UiNavigationLogic",true);
            uiLayer = game.GetType("CSharpScript.Game.Ui.UiLayer", true);
            battleModel = game.GetType("CSharpScript.Game.Module.BattleUi.BattleUiModel", true);
            skillButtonModel = game.GetType("CSharpScript.Game.Module.SkillButtonUi.SkillButtonUiModel", true);
            formationController = game.GetType("FormationDataController", true);
            info = core.GetType("CSharpScript.Core.Common.Info", true);
            childType = game.GetType("CSharpScript.Game.Module.BattleUi.EBattleUiChild", true);
            nativeChildren=Enum.GetNames(childType);
            reasonType = game.GetType("CSharpScript.Game.Module.BattleUi.EBattleUiVisibleReason", true);
            vector = engine.GetType("UnrealEngine.FVector", true); vector2 = engine.GetType("UnrealEngine.FVector2D", true);
            uiItem=engine.GetType("UnrealEngine.UUIItem",true);
            lgui = game.GetType("LguiUtil", true); multiKey = game.GetType("InputMultiKeyItem", true);
            actionKey = game.GetType("InputActionOrAxisKeyItem", true);
            rendering = engine.GetType("UnrealEngine.UKismetRenderingLibrary", true);
            if (Convert.ToInt32(Enum.Parse(reasonType, "UiControl")) != 10) throw new InvalidOperationException("HUD visibility contract changed");
            bound = true;
        }
        private static Layout Save(object item) {
            Layout saved;
            if (Layouts.TryGetValue(item, out saved)) return saved;
            saved = new Layout { Item = item, Parent = Call(item, "GetAttachParent"), Scale = Read(item, "RelativeScale3D"),
                Pivot = Call(item, "GetPivot"), Horizontal = Call(item, "GetAnchorHAlign"), Vertical = Call(item, "GetAnchorVAlign"),
                X = Number(item, "GetAnchorOffsetX"), Y = Number(item, "GetAnchorOffsetY"), Width = Number(item, "GetWidth"), Height = Number(item, "GetHeight"),
                StretchLeft = Number(item, "GetStretchLeft"), StretchRight = Number(item, "GetStretchRight"), StretchTop = Number(item, "GetStretchTop"), StretchBottom = Number(item, "GetStretchBottom"),
                Active = (bool)Call(item, "IsUIActiveSelf") };
            saved.ScaleX=Coord(saved.Scale,"X"); saved.ScaleY=Coord(saved.Scale,"Y"); saved.ScaleZ=Coord(saved.Scale,"Z");
            Layouts.Add(item, saved); return saved;
        }
        private static void Place(object item, object parent, string horizontal, string vertical, float px, float py, float x, float y, float scale) {
            if (!Valid(item) || !Valid(parent)) return;
            Layout saved = Save(item);
            if (!ReferenceEquals(Call(item, "GetAttachParent"), parent)) Call(item, "SetUIParent", parent, false);
            MethodInfo h = Method(item.GetType(), "SetAnchorHAlign", 1), v = Method(item.GetType(), "SetAnchorVAlign", 1);
            if (Call(item, "GetAnchorHAlign").ToString() != horizontal) h.Invoke(item, new object[] { EnumValue(h.GetParameters()[0].ParameterType, horizontal) });
            if (Call(item, "GetAnchorVAlign").ToString() != vertical) v.Invoke(item, new object[] { EnumValue(v.GetParameters()[0].ParameterType, vertical) });
            object pivot = Call(item, "GetPivot");
            if (Coord(pivot, "X") != px || Coord(pivot, "Y") != py) Call(item, "SetPivot", V2(px, py));
            SetNumber(item, "AnchorOffsetX", x); SetNumber(item, "AnchorOffsetY", y);
            bool fixedSize=FixedGlyphs.ContainsKey(item);
            float sx=fixedSize?scale:saved.ScaleX*scale, sy=fixedSize?scale:saved.ScaleY*scale, sz=fixedSize?scale:saved.ScaleZ*scale;
            object current = Read(item, "RelativeScale3D");
            if (sx != Coord(current,"X") || sy != Coord(current,"Y") || sz != Coord(current,"Z"))
                Call(item, "SetUIRelativeScale3D", Activator.CreateInstance(vector,new object[]{sx,sy,sz}));
        }
        private static void SetNumber(object item, string property, float value) {
            if (property == "Alpha") { SetLocalAlpha(item, value); return; }
            if (Number(item, "Get" + property) != value) SetFloatCall(item, "Set" + property, value);
        }
        private static float LocalAlpha(object item) { return ReadFloat(item, "Alpha"); }
        private static void SetLocalAlpha(object item, float value) {
            if (LocalAlpha(item) != value) SetFloatCall(item, "SetUIItemAlpha", value);
        }
        private static void RestoreLayouts() {
            foreach (Layout saved in Layouts.Values) {
                try {
                    if (!Valid(saved.Item)) continue;
                    if(saved.Navigation&&!SameItem(Call(saved.Item,"GetAttachParent"),saved.NavigationParent))continue;
                    if (saved.Parent == null || Valid(saved.Parent)) Call(saved.Item, "SetUIParent", saved.Parent, false);
                    Call(saved.Item, "SetAnchorHAlign", saved.Horizontal); Call(saved.Item, "SetAnchorVAlign", saved.Vertical);
                    Call(saved.Item, "SetPivot", saved.Pivot); Call(saved.Item, "SetWidth", saved.Width); Call(saved.Item, "SetHeight", saved.Height);
                    if (saved.Horizontal.ToString() == "Stretch") { Call(saved.Item, "SetStretchLeft", saved.StretchLeft); Call(saved.Item, "SetStretchRight", saved.StretchRight); }
                    else Call(saved.Item, "SetAnchorOffsetX", saved.X);
                    if (saved.Vertical.ToString() == "Stretch") { Call(saved.Item, "SetStretchTop", saved.StretchTop); Call(saved.Item, "SetStretchBottom", saved.StretchBottom); }
                    else Call(saved.Item, "SetAnchorOffsetY", saved.Y);
                    Call(saved.Item, "SetUIRelativeScale3D", saved.Scale);
                    if(!saved.Navigation&&!saved.PreserveNativeActive)Call(saved.Item, "SetUIActive", saved.Active);
                } catch { errors++; }
            }
            Layouts.Clear();
        }
        private static void Visibility(string name, bool hide) {
            if (!hide && !Hidden.Contains(name)) return;
            object child = EnumValue(childType, name), reason = EnumValue(reasonType, "UiControl");
            IList masks = (IList)Read(data, "SubVisibleStateList");
            int[] reasons = (int[])masks[Convert.ToInt32(child)];
            bool owned = (reasons[10] & (1 << SubReason)) != 0;
            if (hide && !Hidden.Contains(name)) {
                if (owned) throw new InvalidOperationException("HUD visibility slot already owned: " + name);
                Hidden.Add(name);
            }
            // Read the live reason bit: native resets still require reapplying our hide.
            if (owned != hide) Call(data, "SetChildVisible", reason, child, !hide, true, SubReason);
            if (!hide) Hidden.Remove(name);
        }
        private static void Release() {
            bool pureMode = false;
            try { object pure = bound ? Read(Instance(battleModel), "PureModeData") : null; pureMode = pure != null && (bool)Read(pure, "IsOpen"); } catch { }
            CaptureFadeRestore();
            if (data != null) foreach (string name in new List<string>(Hidden)) {
                try { Visibility(name, false); } catch { errors++; }
            }
            Hidden.Clear(); RestoreLayouts();
            foreach (KeyValuePair<object, float> alpha in SkillAlphas) {
                try { if (!pureMode && Valid(alpha.Key) && LocalAlpha(alpha.Key) == 0) SetLocalAlpha(alpha.Key, alpha.Value); } catch { errors++; }
            }
            SkillAlphas.Clear();
            // Native show callbacks and original parent restoration run before alpha recovery.
            RestoreFade(pureMode);
            foreach(object key in OwnedKeys) Call(key,"DestroyCompatible");
            OwnedKeys.Clear(); SkillKeys.Clear(); SkillControls.Clear(); SkillRow.Clear(); SkillActions.Clear(); LaidOutSkills.Clear();
            for (int i = OwnedItems.Count - 1; i >= 0; i--) if (Valid(OwnedItems[i])) Call(Call(OwnedItems[i], "GetOwner"), "K2_DestroyActor");
            OwnedItems.Clear(); teamFrame = skillFrame = wheelGraphic = wheelKey = wheelTexture = dpadGraphic = dpadTexture = motorcycleAlternateJumpKey = null;
            KeyBindings.Clear();
            VisualCenters.Clear();
            FixedGlyphs.Clear();
            data = view = null;
            try { RestoreStrengthLayout(); } catch { errors++; }
            RestoreStrengthAlphas();
            staminaOpacity = 1;
            clockReady = combatHidden = false; hudOpacity = extendedOpacity = guidanceOpacity = 1; teamItems = wheelItems = 0;
            miniMapRoot=miniMapContentRoot=trackingRoot=missionRoot=null;TouchedFades.Clear();ProtectedRoots.Clear();StaleFades.Clear();
        }
        private static void SkillVisibility(object root, bool hide, bool pureMode) {
            if (!Valid(root)) return;
            float saved, current = LocalAlpha(root);
            if (hide) {
                float baseline=BaseAlpha(root);
                if (!SkillAlphas.TryGetValue(root, out saved)) SkillAlphas.Add(root, baseline);
                else if (current != 0) SkillAlphas[root] = baseline;
                if (current != 0) SetLocalAlpha(root, 0f);
            } else if (SkillAlphas.TryGetValue(root, out saved)) {
                if (!pureMode && current == 0) SetLocalAlpha(root, saved);
                SkillAlphas.Remove(root);
            }
        }
        private static void HideCornerInfo(object manager) {
            MethodInfo getView = Method(uiManager, "GetViewByName", 1);
            object battle = getView.Invoke(manager, new object[] { Read(getView.GetParameters()[0].ParameterType, "BattleView") });
            if (battle != null) HideCorner(Root(Call(battle, "GetPositionPanel")));
            object uid = getView.Invoke(manager, new object[] { Read(getView.GetParameters()[0].ParameterType, "UidView") });
            HideCorner(Root(uid));
            if(CornerAlphas.Count>2)foreach(object root in new List<object>(CornerAlphas.Keys))
                if(!Valid(root))CornerAlphas.Remove(root);
        }
        private static object PlotView(object manager, string name) {
            MethodInfo getView = Method(uiManager, "GetViewByName", 1);
            object current = getView.Invoke(manager, new object[] { Read(getView.GetParameters()[0].ParameterType, name) });
            return current != null && !(bool)Read(current,"IsDestroyOrDestroying") ? current : null;
        }
        private static void HidePlotItem(object item) {
            if (!Valid(item)) return;
            PlotRoots[item]=true;
            float alpha=LocalAlpha(item);
            if (!PlotAlphas.ContainsKey(item) || alpha != 0) PlotAlphas[item]=alpha;
            // Keep Active, hit testing and all native input callbacks intact.
            SetLocalAlpha(item,0);
        }
        private static void HidePlotButton(object panel, int index) {
            object button=Call(panel,"GetButton",index);
            if(button!=null)HidePlotItem(Call(Read(button,"RootUIComp"),"Get"));
        }
        private static bool DialogueNavigation(object config) {
            if(config==null)return false;
            object root=Call(Read(config,"RootUIComp"),"Get");
            for(object node=root;Valid(node);node=Call(node,"GetAttachParent"))
                foreach(object dialogue in DialogueRoots)if(SameItem(node,dialogue))return true;
            return false;
        }
        private static void HidePlotHotkey(object panel) {
            object root=Root(panel);
            if(Valid(root)){HidePlotItem(root);plotHotkeysHidden++;}
        }
        private static void UpdatePlotHotkeys(object showing) {
            object navigation=Instance(navigationManager);
            if(navigation!=null){
                foreach(object entry in (IEnumerable)Read(navigation,"NavigationViewMap")){
                    object handle=Read(entry,"Value");
                    foreach(object panelEntry in (IEnumerable)Call(handle,"GetPanelConfigMap")){
                        object config=Read(panelEntry,"Value");
                        if(!DialogueNavigation(config))continue;
                        object items=Read(config,"HotKeyItemSet");
                        if(items!=null)foreach(object item in (IEnumerable)items)HidePlotHotkey(item);
                    }
                }
            }
            // Async hotkeys show before AddHotKeyItem. Resolve their real owner at the show entry.
            if(showing!=null)for(Type type=showing.GetType();type!=null;type=type.BaseType){
                if(type.Name!="HotKeyItem"&&type.Name!="HotKeyComponent")continue;
                object actor=Call(showing,"GetRootActor");
                object config=Method(navigationLogic,"FindUiNavigationPanelConfig",1).Invoke(null,new object[]{actor});
                if(DialogueNavigation(config))HidePlotHotkey(showing);
                break;
            }
        }
        private static object TryPlotView(object manager, string name) {
            try { return PlotView(manager, name); } catch { return null; }
        }
        private static void UpdatePlotUi(object manager, bool enabled, object showing) {
            plotCleanEnabled=enabled;
            PlotRoots.Clear();DialogueRoots.Clear();plotHotkeysHidden=0;
            if(enabled && manager!=null){
                foreach(string name in DialogueViews){
                    object plot=PlotView(manager,name);
                    if(plot!=null){
                        DialogueRoots.Add(Root(plot));
                        foreach(int index in PlotButtons)HidePlotButton(plot,index);
                        foreach(int index in PlotDecorations)HidePlotItem(Call(plot,"GetItem",index));
                        HidePlotItem(Call(plot,"GetSprite",9));
                        // The gamepad auto-play hint is separate from the auto-play button root.
                        HidePlotItem(Call(plot,"GetText",50));
                    }
                }
                object hud=PlotView(manager,"PlotViewHUD");
                if(hud!=null){
                    DialogueRoots.Add(Root(hud));
                    HidePlotItem(Call(hud,"GetItem",3));
                    object sequence=Read(hud,"EntitySequenceView");
                    if(sequence!=null)HidePlotButton(sequence,1);
                }
                object giant=TryPlotView(manager,"PlotGiantSubtitleView");
                if(giant!=null){
                    DialogueRoots.Add(Root(giant));
                    try { HidePlotItem(Call(giant,"GetItem",3)); } catch { }
                }
                object activity=TryPlotView(manager,"ActivityGamePlayPlotView");
                if(activity!=null){
                    DialogueRoots.Add(Root(activity));
                    try { HidePlotItem(Call(activity,"GetSprite",7)); } catch { }
                    try { HidePlotItem(Call(activity,"GetItem",9)); } catch { }
                    try { HidePlotItem(Call(activity,"GetItem",23)); } catch { }
                }
                if(DialogueRoots.Count!=0)UpdatePlotHotkeys(showing);
            }
            if(PlotAlphas.Count!=PlotRoots.Count){
                foreach(object item in new List<object>(PlotAlphas.Keys))if(!PlotRoots.ContainsKey(item)){
                    if(Valid(item)&&LocalAlpha(item)==0)SetLocalAlpha(item,PlotAlphas[item]);
                    PlotAlphas.Remove(item);
                }
            }
        }
        private static void ReleaseCorners() {
            foreach (KeyValuePair<object,float> alpha in CornerAlphas)
                if (Valid(alpha.Key) && LocalAlpha(alpha.Key)==0) SetLocalAlpha(alpha.Key,alpha.Value);
            CornerAlphas.Clear();
        }
        private static void HideCorner(object root) {
            if (!Valid(root)) return;
            float current = LocalAlpha(root);
            if (!CornerAlphas.ContainsKey(root) || current != 0) CornerAlphas[root] = current;
            SetLocalAlpha(root, 0f);
        }
        private static float CombatOpacity(bool autoHide, bool fighting, double elapsed, int delay) {
            if (!autoHide || fighting) return 1;
            double progress = Math.Max(0, Math.Min(1, (elapsed - delay) / 1.2));
            return (float)(1 - progress * progress * (3 - 2 * progress));
        }
        private static float BaseAlpha(object root) {
            float current = LocalAlpha(root),style; FadeAlpha alpha;
            if(FadeAlphas.TryGetValue(root,out alpha)&&Math.Abs(current-alpha.Applied)<.00001f)return alpha.Base;
            return current==0&&SkillAlphas.TryGetValue(root,out style)?style:current;
        }
        private static void FadeRoot(object root, float opacity, bool pureMode) {
            if(root==null)return;
            FadeAlpha alpha;bool owned=FadeAlphas.TryGetValue(root,out alpha);
            if(opacity==1&&!pureMode&&!owned)return;
            if (!Valid(root)) return;
            TouchedFades[root]=true;
            float current = LocalAlpha(root);
            float styleBase;bool styleHidden=SkillAlphas.TryGetValue(root,out styleBase);
            if (!owned) {
                alpha = new FadeAlpha { Base = styleHidden&&current==0?styleBase:current, Applied = current }; FadeAlphas.Add(root, alpha);
            } else if (Math.Abs(current - alpha.Applied) >= .00001f&&!(styleHidden&&current==0)) alpha.Base = current;
            float value = pureMode||styleHidden ? 0 : alpha.Base * opacity;
            if (current != value) SetLocalAlpha(root, value);
            alpha.Applied = LocalAlpha(root);
            if (opacity == 1 && !pureMode) FadeAlphas.Remove(root);
        }
        private static void CaptureFadeRestore() {
            foreach (KeyValuePair<object, FadeAlpha> entry in FadeAlphas)
                entry.Value.Restore = Valid(entry.Key) && Math.Abs(LocalAlpha(entry.Key) - entry.Value.Applied) < .00001f;
        }
        private static void RestoreFade(bool pureMode) {
            foreach (KeyValuePair<object, FadeAlpha> entry in FadeAlphas) {
                try {
                    if (!pureMode && Valid(entry.Key) && (entry.Value.Restore || Math.Abs(LocalAlpha(entry.Key) - entry.Value.Applied) < .00001f))
                        SetLocalAlpha(entry.Key, entry.Value.Base);
                } catch { errors++; }
            }
            FadeAlphas.Clear();
        }
        private static void ProtectAncestors(object child) {
            for(object node=child;Valid(node);node=Call(node,"GetAttachParent"))
                ProtectedRoots[(IntPtr)Read(node,"_NativePtr")]=true;
        }
        private static bool SameItem(object a,object b) {
            return a==null||b==null?ReferenceEquals(a,b):(IntPtr)Read(a,"_NativePtr")== (IntPtr)Read(b,"_NativePtr");
        }
        private static void FadeHudRoot(object root,float opacity,bool pureMode) {
            // A HUD group may contain a protected navigation widget. Hide its leaves instead.
            if(root!=null&&opacity<1&&ProtectedRoots.ContainsKey((IntPtr)Read(root,"_NativePtr")))opacity=1;
            FadeRoot(root,opacity,pureMode);
        }
        private static object Panel(IDictionary panels,int index){return panels.Contains(index)?panels[index]:null;}
        private static void PrepareVisibilityRoots() {
            IDictionary panels=(IDictionary)Read(view,"PanelMap");object top=Panel(panels,5),center=Panel(panels,6);
            object mini=top==null?null:Read(top,"MiniMapView");
            miniMapRoot=Root(mini);
            miniMapContentRoot=mini==null?null:Root(Read(mini,"MiniMap"));
            trackingRoot=center==null?null:Call(center,"GetItem",0);
            missionRoot=Root(Panel(panels,1));
        }
        private static void ProtectNavigation() {
            ProtectedRoots.Clear();if(hideMode!=2&&GroupOpacity(0,1)==1){ProtectAncestors(miniMapRoot);ProtectAncestors(miniMapContentRoot);}
            if(hideMode!=2){if(GroupOpacity(1,1)==1)ProtectAncestors(missionRoot);if(guidanceOpacity==1)ProtectAncestors(trackingRoot);}
        }
        private static float GroupOpacity(int part,float ordinary) {
            return Math.Min(cinemaOpacity,hideMode==3?((customMask&(1<<part))!=0?customOpacity:1):ordinary);
        }
        private static void ConfigureVisibility(int settings,float hiddenOpacity,bool pureMode) {
            hideMode=(settings>>16)&3;hideGuidance=(settings&(1<<18))!=0;customMask=(settings>>19)&255;customOpacity=hiddenOpacity;
            float opacity=hideMode==0?1:hiddenOpacity;
            hudOpacity=pureMode?0:GroupOpacity(3,opacity);extendedOpacity=hideMode==2?hudOpacity:cinemaOpacity;
            skillOpacity=pureMode?0:GroupOpacity(4,opacity);partyOpacity=pureMode?0:GroupOpacity(2,extendedOpacity);
            guidanceOpacity=GroupOpacity(6,hideMode==2?opacity:1);
            staminaOpacity=pureMode?0:GroupOpacity(7,extendedOpacity);
            combatHidden=opacity==0;
        }
        private static void ApplyNativeVisibility() {
            foreach(string child in nativeChildren){
                if(child=="Ignore"||child=="MaxCount")continue;
                Visibility(child,(child=="MiniMap"?GroupOpacity(0,extendedOpacity)==0:hideMode==2&&extendedOpacity==0)||child=="TopButton"||child=="Chat");
            }
        }
        private static void PositionNavigation(float unit) {
            IDictionary map=(IDictionary)Read(view,"PanelMap");object top=Panel(map,5),mini=top==null?null:Read(top,"MiniMapView");
            object battleRoot=Root(view);
            if(Valid(Root(mini))){object root=Root(mini);Place(root,battleRoot,"Left","Top",0,1,28*unit,-24*unit,1);Layout saved=Save(root);saved.Navigation=true;saved.NavigationParent=battleRoot;}
            object mission=Panel(map,1);
            if(Valid(Root(mission))){object root=Root(mission);Place(root,battleRoot,"Left","Top",0,1,30*unit,-258*unit,1);Layout saved=Save(root);saved.Navigation=true;saved.NavigationParent=battleRoot;}
        }
        private static void ApplyHudVisibility(bool pureMode) {
            IDictionary panels=(IDictionary)Read(view,"PanelMap");object top=Panel(panels,5),center=Panel(panels,6);
            if(top!=null){
                SkillVisibility(Root(Read(top,"HomeButton")),true,false);
                SkillVisibility(Root(Read(top,"GamepadTopPanel")),true,false);
            }
            FadeRoot(miniMapRoot,GroupOpacity(0,extendedOpacity),pureMode);
            FadeRoot(miniMapContentRoot,GroupOpacity(0,extendedOpacity),pureMode);
            FadeRoot(missionRoot,GroupOpacity(1,extendedOpacity),pureMode);
            FadeRoot(trackingRoot,guidanceOpacity,pureMode);
            foreach(DictionaryEntry entry in panels){
                int index=(int)entry.Key;object panel=entry.Value;
                if(panel==null||index==1||index==5||index==6||index==8||index==9)continue;
                string child=Read(panel,"ChildType").ToString();
                if(Array.IndexOf(CombatChildren,child)<0&&child!="SkillButton"&&child!="GamepadSkillButton")FadeHudRoot(Root(panel),extendedOpacity,pureMode);
            }
            if(top!=null)FadeHudRoot(Root(top),extendedOpacity,pureMode);
            if(center!=null){
                for(int i=1;i<=4;++i)FadeHudRoot(Call(center,"GetItem",i),extendedOpacity,pureMode);
                // The keyboard row already shows these actions and the alternate jump binding.
                FadeRoot(Root(Read(center,"MotorcycleControlPanel")),gamepad?skillOpacity:0,pureMode);
            }
            object layer=Instance(uiLayer);
            if(layer!=null)foreach(int unit in HudUnits)FadeHudRoot(Call(layer,"GetBattleViewUnit",unit),extendedOpacity,pureMode);
            // All means every gameplay HUD root, including relocated widgets and our own frames.
            FadeRoot(Root(view),extendedOpacity,pureMode);
            FadeRoot(teamFrame,partyOpacity,pureMode);
            FadeRoot(Root(Read(view,gamepad?"GamepadFormationPanel":"FormationPanel")),partyOpacity,pureMode);
            object manager=Instance(uiManager);MethodInfo getView=Method(uiManager,"GetViewByName",1);
            object ping=getView.Invoke(manager,new object[]{Read(getView.GetParameters()[0].ParameterType,"PingView")});
            FadeRoot(Root(ping),GroupOpacity(5,extendedOpacity),pureMode);
            if(hideMode==2||cinemaOpacity<1)FadeRoot(skillFrame,extendedOpacity,pureMode);
        }
        private static void PruneFades(bool pureMode) {
            StaleFades.Clear();foreach(object root in FadeAlphas.Keys)if(!TouchedFades.ContainsKey(root))StaleFades.Add(root);
            foreach(object root in StaleFades){
                FadeAlpha alpha=FadeAlphas[root];
                if(!pureMode&&Valid(root)&&Math.Abs(LocalAlpha(root)-alpha.Applied)<.00001f)SetLocalAlpha(root,alpha.Base);
                FadeAlphas.Remove(root);
            }
        }
        private static void FadeCombatPanels(bool pureMode) {
            IDictionary panels = (IDictionary)Read(view, "PanelMap");
            foreach (object panel in panels.Values) {
                if (panel == null) continue;
                string child = Read(panel, "ChildType").ToString();
                if (Array.IndexOf(CombatChildren, child) >= 0 || child == "SkillButton" || child == "GamepadSkillButton")
                    FadeHudRoot(Root(panel), hideMode==3?(child=="RoleState"?hudOpacity:child=="SkillButton"||child=="GamepadSkillButton"?skillOpacity:cinemaOpacity):hudOpacity, pureMode);
            }
        }
        private static object Copy(object source, object parent) {
            object item = Call(Instance(lgui), "CopyItem", source, parent);
            OwnedItems.Add(item); return item;
        }
        private static object Frame(object template, object parent) {
            object item = Copy(template, parent);
            // The extra container supplies an empty UI actor without a native auto-layout.
            IEnumerable children = (IEnumerable)Call(item, "GetAttachUIChildren");
            foreach (object child in children) Call(child, "SetUIActive", false);
            Call(item, "SetRaycastTarget", false); Call(item, "SetUIActive", true);
            Call(item, "SetUIRelativeScale3D", Activator.CreateInstance(vector, new object[] { 1f, 1f, 1f }));
            return item;
        }
        private static void Mirror(object frame, object native, float opacity) {
            bool active = BoolCall(native, "IsUIActiveInHierarchy");
            if (BoolCall(frame, "IsUIActiveSelf") != active) SetBoolCall(frame, "SetUIActive", active);
            // Use local alpha so a parent fade cannot become a child's saved opacity.
            SetNumber(frame, "Alpha", BaseAlpha(native) * opacity);
        }
        private static void PartySlotVisible(object root,bool occupied) {
            if(BoolCall(root,"IsUIActiveSelf")!=occupied)SetBoolCall(root,"SetUIActive",occupied);
        }
        private static float Coord(object value, string axis) { return ReadFloat(value, axis); }
        private static void CenterVisual(object root, object visual, object frame, string horizontal, float x, float y, float scale) {
            object center;
            if (!VisualCenters.TryGetValue(visual, out center)) {
                // Native LGUI positions lie in X/Z. Capture prefab-local geometry once,
                // before reparenting; render-time viewport caches never feed this layout.
                object local = Call(visual, "GetLocalSpaceCenter");
                float cx = Coord(local,"X"), cy = Coord(local,"Y");
                for (object node = visual; !ReferenceEquals(node, root); node = Call(node,"GetAttachParent")) {
                    object position = Read(node,"RelativeLocation"), size = Read(node,"RelativeScale3D");
                    cx = Coord(position,"X") + cx * Coord(size,"X");
                    cy = Coord(position,"Z") + cy * Coord(size,"Z");
                }
                center = V2(cx,cy); VisualCenters.Add(visual,center);
            }
            Layout saved = Save(root);
            Place(root, frame, horizontal, "Bottom", Coord(saved.Pivot,"X"), Coord(saved.Pivot,"Y"),
                x - Coord(center,"X") * Coord(saved.Scale,"X") * scale,
                y - Coord(center,"Y") * Coord(saved.Scale,"Z") * scale, scale);
        }
        private static object SkillGraphic(object item) {
            object texture = Read(item, "SkillTexture");
            return Valid(texture) && (bool)Call(texture, "IsUIActiveSelf") ? texture : Read(item, "SkillSprite");
        }
        private static void Glyph(object item, object frame, string side, float x, float y, float size, bool hide) {
            if (!Valid(item)) return;
            Save(item); FixedGlyphs[item]=true;
            Place(item, frame, side, "Bottom", .5f, .5f, x, y, 1);
            // Key textures have fixed bounds; native key-container offsets and scales are discarded.
            SetNumber(item,"Width",size); SetNumber(item,"Height",size);
            SkillVisibility(item,hide,false);
        }
        private static void KeyGlyphs(object key, object frame, string side, float x, float y, float unit, bool hide, bool formation, float? alternateCenter = null) {
            if (formation) {
                object sub = Call(key,"GetTexture",2);
                bool combined = (bool)Call(sub,"IsUIActiveSelf");
                Glyph(Call(key,"GetTexture",0),frame,side,x-(combined?26:0)*unit,y,36*unit,hide);
                Glyph(sub,frame,side,x+26*unit,y,36*unit,hide);
                SkillVisibility(Call(key,"GetText",1),true,false);
            } else {
                object one = Read(key,"OneInputKeyItem"), two = Read(key,"TwoInputKeyItem");
                bool mainShown=one!=null&&Valid(Root(one))&&(bool)Call(Root(one),"IsUIActiveSelf");
                bool combined = two != null && Valid(Root(two)) && (bool)Call(Root(two),"IsUIActiveSelf");
                if (one != null && Valid(Root(one))) Glyph(Call(one,"GetTexture",0),frame,side,x-(combined?26:0)*unit,y,36*unit,hide||!mainShown);
                if (two != null && Valid(Root(two))) Glyph(Call(two,"GetTexture",0),frame,side,x+26*unit,y,36*unit,hide||!combined);
                object separator=Call(key,"GetText",0);
                Save(separator); FixedGlyphs[separator]=true;
                Place(separator,frame,side,"Bottom",.5f,.5f,alternateCenter.GetValueOrDefault(x),y,1);
                SetNumber(separator,"Width",16*unit); SetNumber(separator,"Height",36*unit);
                Call(separator,"SetFontSize",30*unit);
                Call(separator,"SetText",alternateCenter.HasValue?"/":"+",true);
                SkillVisibility(separator,hide||(!combined&&!alternateCenter.HasValue),false);
            }
        }
        private static object NewKey(object template,object parent) {
            object root=Copy(Root(template),parent);
            object key=Activator.CreateInstance(multiKey,new object[]{true,true,null});
            Call(key,"CreateThenShowByActorAsync",Call(root,"GetOwner"),null,false);
            OwnedKeys.Add(key); return key;
        }
        private static bool KeyReady(object key) {
            object one=Read(key,"OneInputKeyItem");
            return Valid(Root(key)) && Read(key,"InputKeyDisplayData")!=null && one!=null && Valid(Root(one));
        }
        private static bool BindAction(object key,string name) {
            // SkillButtonData.Reset clears this during scene transitions.
            if(string.IsNullOrEmpty(name)){KeyBindings.Remove(key);return false;}
            if(!KeyReady(key))return false;
            string previous;
            if(!KeyBindings.TryGetValue(key,out previous)||previous!=name) {
                object action=Activator.CreateInstance(actionKey);
                actionKey.GetField("ActionOrAxisName").SetValue(action,name);
                Call(key,"RefreshByActionOrAxis",action,false); KeyBindings[key]=name;
            }
            Call(key,"SetActive",true); return true;
        }
        private static object ImportTexture(string name) {
                string path = Path.Combine(Path.GetDirectoryName(typeof(ImmersiveHud).Assembly.Location), name);
                using (Stream stream = typeof(ImmersiveHud).Assembly.GetManifestResourceStream("WuWaCamera."+name)) {
                    byte[] bytes = new byte[stream.Length];
                    int offset = 0, read;
                    while ((read = stream.Read(bytes, offset, bytes.Length - offset)) != 0) offset += read;
                    File.WriteAllBytes(path, bytes);
                }
                object texture = Method(rendering, "ImportFileAsTexture2D", 2).Invoke(null, new object[] { Call(teamFrame, "GetOwner"), path });
                if (texture == null) throw new InvalidOperationException("HUD texture import failed: "+name);
                return texture;
        }
        private static void CreateWheel(object portrait) {
            wheelTexture=ImportTexture("HudWheel.png"); dpadTexture=ImportTexture("HudDpad.png");
            // Portrait texture actors do not carry skill-button texture transitions.
            wheelGraphic = Copy(portrait, teamFrame);
            Call(wheelGraphic, "SetUIRelativeScale3D", Activator.CreateInstance(vector, new object[] { 1f, 1f, 1f }));
            Call(wheelGraphic, "SetTexture", wheelTexture);
            Call(wheelGraphic, "SetRaycastTarget", false);
            dpadGraphic=Copy(portrait,teamFrame);
            Call(dpadGraphic,"SetUIRelativeScale3D",Activator.CreateInstance(vector,new object[]{1f,1f,1f}));
            Call(dpadGraphic,"SetTexture",dpadTexture); Call(dpadGraphic,"SetRaycastTarget",false);
        }
        private static int CompareSkills(SkillControl left,SkillControl right) {
            int order=left.Slot.CompareTo(right.Slot);
            if(order!=0)return order;
            order=left.DesktopOrder.CompareTo(right.DesktopOrder);
            if(order!=0)return order;
            order=left.Type.CompareTo(right.Type);
            return order!=0?order:string.CompareOrdinal(left.Action,right.Action);
        }
        private static void BuildSkillRow(IEnumerable items,IList desktopOrder,bool drivingMotorcycle) {
            SkillControls.Clear(); SkillRow.Clear(); SkillActions.Clear(); LaidOutSkills.Clear();
            int[] baseTypes=drivingMotorcycle?MotorcycleSkillTypes:SkillTypes;
            foreach(object item in items){
                object root=Root(item);
                if(!Valid(root)||!BoolCall(root,"IsUIActiveSelf")||!BoolCall(item,"IsVisible"))continue;
                object skill=Call(item,"GetSkillButtonData");
                if(skill==null)continue;
                int type=Convert.ToInt32(Call(skill,"GetButtonType"));
                if(type==0)continue;
                int preferred=Array.IndexOf(baseTypes,drivingMotorcycle&&type==4?1:type);
                int order=desktopOrder==null?-1:desktopOrder.IndexOf(type);
                // Driving uses the desktop action list. The pad supplies the glyphs,
                // not extra circles from its shortcut or modifier panels.
                if(gamepad&&drivingMotorcycle){
                    if(order<0)continue;
                }else if(gamepad&&preferred<0&&order<0&&!BoolCall(item,"get_IsSubButton"))continue;
                SkillControls.Add(new SkillControl { Item=item, Type=type,
                    Slot=preferred<0?int.MaxValue:baseTypes.Length-1-preferred,
                    DesktopOrder=order<0?int.MaxValue:order, Action=(string)Call(skill,"GetActionName") });
            }
            SkillControls.Sort(CompareSkills);
            for(int i=0;i<baseTypes.Length;i++)SkillRow.Add(null);
            bool expandedDesktopRow=false;
            int lastDrivingType=0;
            foreach(SkillControl control in SkillControls){
                // CompareSkills groups the main and modifier widgets of the same type.
                if(drivingMotorcycle&&control.Type==lastDrivingType)continue;
                if(!string.IsNullOrEmpty(control.Action)){
                    if(SkillActions.ContainsKey(control.Action))continue;
                    SkillActions.Add(control.Action,true);
                }
                if(control.Slot<baseTypes.Length&&SkillRow[control.Slot]==null)SkillRow[control.Slot]=control.Item;
                else {
                    SkillRow.Add(control.Item);
                    expandedDesktopRow|=!gamepad||control.DesktopOrder!=int.MaxValue;
                }
                LaidOutSkills[control.Item]=true;
                lastDrivingType=control.Type;
            }
            // A context such as sailing can replace most of the ordinary actions.
            // Keep ordinary positions stable, and close holes in the longer context row.
            if(expandedDesktopRow&&!drivingMotorcycle)SkillRow.RemoveAll(SkillMissing);
        }
        private static bool SkillMissing(object item) { return item==null; }
        private static int SkillsPerRow(float width,float unit,float scale) {
            return Math.Max(5,(int)(width*.46f/(SkillSpacing*unit*scale)));
        }
        private static float SkillX(int slot,int columns,float unit) {
            return -(slot%columns+.5f)*SkillSpacing*unit;
        }
        private static float SkillY(int slot,int columns,float unit) {
            return (slot/columns*SkillRowSpacing+74f)*unit;
        }
        private static bool HasMotorcycleAlternateJump(object hints) {
            object prompt = hints==null?null:Call(hints,"GetItem",2);
            return Valid(prompt) && BoolCall(prompt,"IsUIActiveInHierarchy");
        }
        private static void HideMotorcycleCameraButton(object skills,bool drivingMotorcycle) {
            // The desktop Aim widget becomes the stock camera-view button while driving.
            SkillVisibility(Call(skills,"GetItem",6),drivingMotorcycle,false);
        }
        private static bool BindMotorcycleAlternateJump(object template,object primary,int primaryKeys) {
            if(motorcycleAlternateJumpKey==null)motorcycleAlternateJumpKey=NewKey(template,skillFrame);
            if(!BindAction(motorcycleAlternateJumpKey,MotorcycleAlternateJumpAction) ||
               Convert.ToInt32(Read(motorcycleAlternateJumpKey,"KeyLength"))!=1)return false;
            if(primaryKeys==0)return true;
            return !Equals(Call(Read(primary,"OneInputKeyItem"),"GetKeyName"),
                Call(Read(motorcycleAlternateJumpKey,"OneInputKeyItem"),"GetKeyName"));
        }
        private static int RoleSlot(object role,object formationData) {
            return Convert.ToInt32(Call(formationData,"GetRolePosition",Read(role,"PlayerId"),Read(role,"RoleConfigId")))-1;
        }
        private static bool FormationReady(object panel,object formationData) {
            if(formationData==null)return false;
            IDictionary positions=(IDictionary)Read(formationData,"PositionItemMap");
            int expected=0,ready=0;
            foreach(object position in positions.Keys) {
                int slot=Convert.ToInt32(position)-1;
                if(slot>=0&&slot<4)expected|=1<<slot;
            }
            if(expected==0)return false;
            foreach(object role in (IEnumerable)Call(panel,"GetFormationItemList")) {
                int slot=RoleSlot(role,formationData);
                if(slot<0||slot>=4)continue;
                object root=Root(role),head=Call(role,"GetTexture",9),key=Read(role,"KeyItem");
                // The game's icon callback activates the portrait only after its async load.
                if(!Valid(root)||!Valid(head)||!Valid(Root(key))||
                   !(bool)Call(root,"IsUIActiveSelf")||!(bool)Call(head,"IsUIActiveSelf")||
                   Call(head,"GetTexture")==null||Number(head,"GetWidth")<=0||Number(head,"GetHeight")<=0)return false;
                ready|=1<<slot;
            }
            return (ready&expected)==expected;
        }
        private static void BindRoleKey(object key,int index) {
            string action="切换角色"+(index+1),previous;
            if(!KeyBindings.TryGetValue(key,out previous)||previous!=action) {
                Call(key,"RefreshAction",action);KeyBindings[key]=action;
            }
        }
        private static void LayoutTrial(object role,object frame,float x,float y,float unit,bool occupied) {
            object trial=Read(role,"TrialComponent"),trialRoot=Root(trial);
            if(!Valid(trialRoot))return;
            object name=Call(trial,"GetText",0);
            if(Valid(name)) {
                Save(name);
                if((bool)Call(name,"IsUIActiveSelf"))Call(name,"SetUIActive",false);
            }
            object badge=Call(trial,"GetSprite",1);
            if(!Valid(badge))return;
            Layout saved=Save(badge);
            if(saved.Height<=0)return;
            FixedGlyphs[badge]=true;
            Place(badge,frame,"Left","Bottom",.5f,.5f,x+36*unit,y+34*unit,1);
            SetNumber(badge,"Height",20*unit);
            SetNumber(badge,"Width",saved.Width/saved.Height*20*unit);
            bool visible=occupied&&(bool)Call(Root(role),"IsUIActiveInHierarchy")&&(bool)Call(trialRoot,"IsUIActiveInHierarchy");
            if((bool)Call(badge,"IsUIActiveSelf")!=visible)Call(badge,"SetUIActive",visible);
        }
        private static void LayoutHud(float scale,bool pureMode,bool drivingMotorcycle) {
            object battleRoot = Root(view);
            if (!Valid(battleRoot)) return;
            float width = Number(battleRoot, "GetWidth"), height = Number(battleRoot, "GetHeight");
            float unit = Math.Min(width / 1920f, height / 1080f);
            object panel = Read(view, gamepad ? "GamepadFormationPanel" : "FormationPanel");
            object formationRoot = Root(panel);
            object skills = Read(view, gamepad ? "GamepadSkillButtonPanel" : "SkillButtonPanel");
            object nativeSkills = Root(skills);
            if (!Valid(formationRoot) || !Valid(nativeSkills)) return;
            IEnumerable items = (IEnumerable)Read(skills, "BattleSkillItemList");
            object first = null;
            foreach (object item in items) {
                if (first == null && Valid(Root(item))) first = item;
            }
            if (first == null) return;
            if (teamFrame == null) {
                object template = Call(first, "GetItem", 8);
                teamFrame = Frame(template, battleRoot); skillFrame = Frame(template, battleRoot);
            }
            // Anchor the unscaled corner first; scale only content inside its own frame.
            Place(teamFrame, battleRoot, "Left", "Bottom", 0, 0, 24 * unit, 24 * unit, scale);
            SetNumber(teamFrame,"Width",400*unit); SetNumber(teamFrame,"Height",380*unit);
            Mirror(teamFrame, formationRoot,partyOpacity);
            teamItems = wheelItems = 0;
            object portrait=null;
            object formationData=Read(Instance(battleModel),"FormationPanelData");
            if(formationData!=null){
                IEnumerable roles = (IEnumerable)Call(panel, "GetFormationItemList");
                foreach (object role in roles) {
                    int index = RoleSlot(role,formationData);
                    bool occupied=index>=0&&index<4;
                    float x=0,y=0;
                    switch (index) {
                        case 0: x = 180; y = 270; break;
                        case 1: x = 296; y = 170; break;
                        case 2: x = 180; y = 70; break;
                        case 3: x = 296; y = 70; break;
                        default: break;
                    }
                    object roleRoot = Root(role);
                    if(!Valid(roleRoot))continue;
                    object head = Call(role, "GetTexture", 9);
                    if(occupied) {
                        if(!Valid(head))continue;
                        if(portrait==null)portrait=head;
                        CenterVisual(roleRoot, head, teamFrame, "Left", x * unit, y * unit, 1);
                        if(index==0)wheelDiameter=Number(head,"GetWidth");
                        teamItems++;
                    } else if((bool)Call(roleRoot,"IsUIActiveSelf")) {
                        // Save before hiding so native active state is restored on Release(),
                        // including gamepad formation items reused by the game when trial roles occupy the wheel.
                        Save(roleRoot);
                    }
                    if(Layouts.ContainsKey(roleRoot)) PartySlotVisible(roleRoot,occupied);
                    LayoutTrial(role,teamFrame,x*unit,y*unit,unit,occupied);
                    object key = Read(role, "KeyItem");
                    if (key != null && Valid(Root(key))) {
                        Save(Root(key));
                        if(occupied)BindRoleKey(key,index);
                        Call(key, "HideMainKey", false); Call(key, "SetActive", true);
                        float kx=x,ky=y;
                        if(index==0)ky+=62; else if(index==1||index==3)kx+=62; else ky-=62;
                        // Gamepad directions are represented by the single central D-pad.
                        if(!gamepad) KeyGlyphs(key,teamFrame,"Left",kx*unit,ky*unit,unit,!occupied||!(bool)Call(roleRoot,"IsUIActiveInHierarchy"),true);
                        else SkillVisibility(Root(key),true,false);
                    }
                }
            }
            object buttonModel=Instance(skillButtonModel);
            IList desktopOrder=buttonModel==null?null:Call(buttonModel,"GetButtonTypeList") as IList;
            BuildSkillRow(items,desktopOrder,drivingMotorcycle);
            foreach (object item in items) {
                object root = Root(item);
                if (!Valid(root)) continue;
                SkillVisibility(root,!LaidOutSkills.ContainsKey(item),false);
                object key=Read(item,"KeyItem");
                if(key!=null)SkillVisibility(Root(key),true,false);
            }
            int columns=SkillsPerRow(width,unit,scale);
            Place(skillFrame, battleRoot, "Right", "Bottom", 1, 0, -24 * unit, 24 * unit, scale);
            SetNumber(skillFrame,"Width",Math.Min(SkillRow.Count,columns)*SkillSpacing*unit);
            SetNumber(skillFrame,"Height",(140+(SkillRow.Count-1)/columns*SkillRowSpacing)*unit);
            Mirror(skillFrame, nativeSkills,skillOpacity);
            bool allowAlternateJump=false, alternateJumpShown=false;
            if (gamepad) foreach (int index in GamepadDecorations) SkillVisibility(Call(skills, "GetItem", index), true, false);
            else {
                SkillVisibility(Call(skills,"GetItem",7),true,false);
                HideMotorcycleCameraButton(skills,drivingMotorcycle);
                if(drivingMotorcycle){
                    object center=Panel((IDictionary)Read(view,"PanelMap"),6);
                    allowAlternateJump=HasMotorcycleAlternateJump(Read(center,"MotorcycleControlPanel"));
                }
            }
            skillsBound=0;
            for (int i = 0; i < Math.Max(SkillRow.Count,SkillKeys.Count); i++) {
                object item = i<SkillRow.Count?SkillRow[i]:null;
                if(item==null) {
                    if(i<SkillKeys.Count&&SkillKeys[i]!=null) {
                        KeyBindings.Remove(SkillKeys[i]);
                        if(KeyReady(SkillKeys[i]))KeyGlyphs(SkillKeys[i],skillFrame,"Right",0,18*unit,unit,true,false);
                    }
                    continue;
                }
                float x=SkillX(i,columns,unit),y=SkillY(i,columns,unit);
                object root=Root(item),graphic=SkillGraphic(item);
                Save(root).PreserveNativeActive=true;
                CenterVisual(root,Valid(graphic)?graphic:root,skillFrame,"Right",x,y,1);
                y-=56*unit;
                object template=Read(item,"KeyItem");
                if(!Valid(Root(template))){
                    if(i<SkillKeys.Count&&KeyReady(SkillKeys[i]))KeyGlyphs(SkillKeys[i],skillFrame,"Right",x,y,unit,true,false);
                    continue;
                }
                while(SkillKeys.Count<=i)SkillKeys.Add(null);
                if(SkillKeys[i]==null)SkillKeys[i]=NewKey(template,skillFrame);
                object key=SkillKeys[i], skill=Call(item,"GetSkillButtonData");
                bool bound=BindAction(key,(string)Call(skill,"GetActionName"));
                int keyCount=bound?Convert.ToInt32(Read(key,"KeyLength")):0;
                bool motorcycleJump=allowAlternateJump&&Convert.ToInt32(Call(skill,"GetButtonType"))==MotorcycleJumpType;
                if(motorcycleJump && keyCount<=1 &&
                   BindMotorcycleAlternateJump(template,key,keyCount)){
                    alternateJumpShown=true;
                    bool paired=keyCount==1;
                    KeyGlyphs(motorcycleAlternateJumpKey,skillFrame,"Right",x+(paired?22*unit:0),y,paired?.8f*unit:unit,false,false);
                    if(paired)KeyGlyphs(key,skillFrame,"Right",x-22*unit,y,.8f*unit,false,false,x);
                    else if(KeyReady(key))KeyGlyphs(key,skillFrame,"Right",x,y,unit,true,false);
                }else if(KeyReady(key))KeyGlyphs(key,skillFrame,"Right",x,y,unit,!bound,false);
                if(keyCount>0 || (motorcycleJump && alternateJumpShown))skillsBound++;
            }
            if(!alternateJumpShown && KeyReady(motorcycleAlternateJumpKey))
                KeyGlyphs(motorcycleAlternateJumpKey,skillFrame,"Right",0,18*unit,unit,true,false);
            if(portrait==null)return;
            // Dedicated compass artwork, sized to the native avatar circle.
            if (wheelGraphic == null) CreateWheel(portrait);
            if(!ReferenceEquals(Call(wheelGraphic,"GetTexture"),wheelTexture))Call(wheelGraphic,"SetTexture",wheelTexture);
            if(!(bool)Call(wheelGraphic,"IsUIActiveSelf"))Call(wheelGraphic,"SetUIActive",true);
            SetNumber(wheelGraphic,"Alpha",1f);
            Place(wheelGraphic, teamFrame, "Left", "Bottom", .5f, .5f, 64 * unit, 170 * unit, 1);
            SetNumber(wheelGraphic,"Width",wheelDiameter*1.12f); SetNumber(wheelGraphic,"Height",wheelDiameter*1.12f);
            if(!ReferenceEquals(Call(dpadGraphic,"GetTexture"),dpadTexture))Call(dpadGraphic,"SetTexture",dpadTexture);
            if(!(bool)Call(dpadGraphic,"IsUIActiveSelf"))Call(dpadGraphic,"SetUIActive",true);
            SetNumber(dpadGraphic,"Alpha",1);
            Place(dpadGraphic,teamFrame,"Left","Bottom",.5f,.5f,180*unit,170*unit,1);
            SetNumber(dpadGraphic,"Width",64*unit);SetNumber(dpadGraphic,"Height",64*unit);
            if (wheelKey == null) {
                wheelKey=NewKey(Read(first,"KeyItem"),teamFrame);
            }
            if (BindAction(wheelKey,"幻象探索选择界面")) {
                KeyGlyphs(wheelKey,teamFrame,"Left",64*unit,112*unit,unit,false,false);
                wheelItems = 1;
            }
            PositionNavigation(unit);
        }
        private static void FadeNativeCinemaHud(){
            object root=null;
            if(cinemaOpacity<1){
                object manager=Instance(uiManager);
                MethodInfo getView=Method(uiManager,"GetViewByName",1);
                if(manager!=null)root=Root(getView.Invoke(manager,new object[]{Read(getView.GetParameters()[0].ParameterType,"BattleView")}));
            }
            if(!ReferenceEquals(root,cinemaNativeRoot)){
                FadeRoot(cinemaNativeRoot,1,false);
                cinemaNativeRoot=root;
            }
            FadeRoot(root,cinemaOpacity,false);
        }
        private static void Update(int settings, double now) {
            bool cinematicHide=(settings&CinematicHide)!=0;
            double dt=cinemaTime<0?.016:Math.Max(0,Math.Min(.05,now-cinemaTime));
            cinemaTime=now;
            cinemaOpacity=cinematicHide?Math.Max(0,cinemaOpacity-(float)(dt/1.2)):Math.Min(1,cinemaOpacity+(float)(dt/.35));
            bool enabled = (settings & 1) != 0;
            if (!enabled) {
                if (view != null) Release();
                else {
                    try { RestoreStrengthLayout(); } catch { }
                    RestoreStrengthAlphas();
                    staminaOpacity = 1;
                }
                FadeNativeCinemaHud();
                stage = cinemaOpacity<1?"CINEMATIC_HUD":"DISABLED"; stopped = false; return;
            }
            if(cinemaNativeRoot!=null){FadeRoot(cinemaNativeRoot,1,false);cinemaNativeRoot=null;}
            if (!bound) Bind();
            object manager = Instance(uiManager), model = Instance(battleModel), controller = Instance(formationController), input = Instance(info);
            if (manager == null || model == null || controller == null || input == null) { Release(); stopped=false; stage = "WAITING_FOR_GAMEPLAY"; return; }
            MethodInfo getView = Method(uiManager, "GetViewByName", 1);
            object currentView = getView.Invoke(manager, new object[] { Read(getView.GetParameters()[0].ParameterType, "BattleView") });
            if (currentView == null || (bool)Read(currentView, "IsDestroyOrDestroying")) { Release(); stopped=false; stage = "WAITING_FOR_HUD"; return; }
            // Showing includes the opening animation. A temporarily covered HUD keeps its layout.
            if (!(bool)Read(currentView,"IsShowOrShowing")) { stage="HUD_SUSPENDED"; return; }
            object currentData = Read(model, "ChildViewData");
            if (currentData == null || !Valid(Root(currentView))) { Release(); stopped=false; stage = "WAITING_FOR_HUD"; return; }
            bool newGamepad = (bool)Call(input, "IsInGamepad");
            object nativeRoot=Root(currentView);
            object nativeFormation=Root(Read(currentView,newGamepad?"GamepadFormationPanel":"FormationPanel"));
            object nativeSkills=Root(Read(currentView,newGamepad?"GamepadSkillButtonPanel":"SkillButtonPanel"));
            if(!Valid(nativeFormation)||!Valid(nativeSkills)) {Release();stopped=false;stage="WAITING_FOR_HUD_CONTENT";return;}
            RefreshOwners(nativeRoot,nativeFormation,nativeSkills);
            // A single transient fault must not end HUD management for the session. The
            // native roots only change on an input-device switch, so retry with a bound.
            if(stopped){ if(now-stoppedAt<2)return; stopped=false; clockReady=false; }
            if (!ReferenceEquals(view, currentView) || !ReferenceEquals(data, currentData) || gamepad != newGamepad) {
                Release(); view = currentView; data = currentData; gamepad = newGamepad;
            }
            if(teamFrame==null) {
                // Portrait readiness is asynchronous. When it never completes after an
                // input-device switch the rebuilt team bar keeps the native layout for
                // the rest of the session, so the gate is time-bounded instead of final.
                if(FormationReady(Read(view,gamepad?"GamepadFormationPanel":"FormationPanel"),Read(model,"FormationPanelData"))) {
                    formationWaiting=false; formationOverride=false;
                } else {
                    if(!formationWaiting){formationWaiting=true;formationWaitAt=now;}
                    if(now-formationWaitAt<2){clockReady=false;stage="WAITING_FOR_FORMATION";return;}
                    formationOverride=true;
                }
            } else formationWaiting=false;
            bool fighting = (bool)Read(controller, "GlobalIsInFight");
            if (!clockReady || now < lastTime || now - lastTime > 1 || fighting || wasFighting) idleStart = now;
            clockReady = true; lastTime = now; wasFighting = inFight = fighting;
            int delay = Math.Max(1, Math.Min(30, (settings >> 1) & 31));
            int percent = Math.Max(60, Math.Min(120, (settings >> 6) & 255));
            bool autoHide = (settings & (1<<14)) != 0;
            object pure = Read(model, "PureModeData");
            bool pureMode = pure != null && (bool)Read(pure, "IsOpen");
            float hiddenOpacity=autoHide?CombatOpacity(true,fighting,now-idleStart,delay):0;
            ConfigureVisibility(settings,hiddenOpacity,pureMode);float opacity=hudOpacity;
            // Shared HUD layers carry navigation and must retain their native visibility.
            ApplyNativeVisibility();
            PrepareVisibilityRoots();TouchedFades.Clear();
            object motorcycle = Read(model,"MotorcycleData");
            LayoutHud(percent / 100f,pureMode,motorcycle!=null && (bool)Read(motorcycle,"IsDriving"));
            ProtectNavigation();
            ApplyHudVisibility(pureMode);
            // Only finish the visibility hide after the alpha transition has completed.
            FadeCombatPanels(pureMode);
            PruneFades(pureMode);
            stage = combatHidden ? "EXPLORATION" : fighting ? "COMBAT" : opacity < 1 ? "FADING_OUT" : autoHide ? "OUT_OF_COMBAT_DELAY" : "HUD_VISIBLE";
        }
        private static void RefreshOwners(object root,object formation,object skills) {
            if(ReferenceEquals(observedRoot,root)&&ReferenceEquals(observedFormation,formation)&&ReferenceEquals(observedSkills,skills))return;
            Release(); observedRoot=root; observedFormation=formation; observedSkills=skills; stopped=false;
        }
        private static string Escape(string value) { return value.Replace("\\", "\\\\").Replace("\"", "\\\"").Replace("\r", " ").Replace("\n", " "); }
        private static string AlphaStatus() {
            if (view == null) return "[]";
            string result = "";
            foreach (object panel in ((IDictionary)Read(view,"PanelMap")).Values) {
                if (panel == null) continue;
                string name = Read(panel,"ChildType").ToString();
                if (name != "RoleState" && name != "SkillButton" && name != "GamepadSkillButton") continue;
                object root = Root(panel); if (!Valid(root)) continue;
                if (result.Length != 0) result += ",";
                result += "{\"child\":\""+name+"\",\"local\":"+LocalAlpha(root).ToString("0.000",System.Globalization.CultureInfo.InvariantCulture)+
                    ",\"observed\":"+Number(root,"GetAlpha").ToString("0.000",System.Globalization.CultureInfo.InvariantCulture)+
                    ",\"active\":"+((bool)Call(root,"IsUIActiveInHierarchy")).ToString().ToLowerInvariant()+
                    ",\"own_hide\":"+Hidden.Contains(name).ToString().ToLowerInvariant()+"}";
            }
            return "["+result+"]";
        }
        private static string PartyStatus() {
            if(view==null||!Valid(teamFrame))return "null";
            try {
                object panel=Read(view,gamepad?"GamepadFormationPanel":"FormationPanel"),formationData=Read(Instance(battleModel),"FormationPanelData");
                string result="{\"frame_alpha\":"+LocalAlpha(teamFrame).ToString("0.000",System.Globalization.CultureInfo.InvariantCulture)+",\"roles\":[";bool first=true;
                foreach(object role in (IEnumerable)Call(panel,"GetFormationItemList")) {
                    int slot=RoleSlot(role,formationData);object root=Root(role),head=Call(role,"GetTexture",9);
                    if(slot<0||slot>=4||!Valid(root)||!Valid(head))continue;
                    if(!first)result+=",";first=false;
                    result+="{\"slot\":"+(slot+1)+",\"active\":"+((bool)Call(root,"IsUIActiveInHierarchy")).ToString().ToLowerInvariant()+
                        ",\"alpha\":"+Number(root,"GetAlpha").ToString("0.000",System.Globalization.CultureInfo.InvariantCulture)+
                        ",\"head_active\":"+((bool)Call(head,"IsUIActiveInHierarchy")).ToString().ToLowerInvariant()+
                        ",\"head_alpha\":"+Number(head,"GetAlpha").ToString("0.000",System.Globalization.CultureInfo.InvariantCulture)+"}";
                }
                return result+"]}";
            }catch{return "{\"unavailable\":true}";}
        }
        private static string NavigationItemStatus(object item) {
            if(!Valid(item))return "null";
            string result="{\"own_fade\":"+(FadeAlphas.ContainsKey(item)?"true":"false")+",\"chain\":[";int depth=0;
            for(object node=item;Valid(node)&&depth<6;node=Call(node,"GetAttachParent"),depth++){
                if(!uiItem.IsInstanceOfType(node))break;
                if(depth!=0)result+=",";
                result+="{\"ptr\":"+((IntPtr)Read(node,"_NativePtr")).ToInt64()+",\"local\":"+LocalAlpha(node).ToString("0.000",System.Globalization.CultureInfo.InvariantCulture)+
                    ",\"observed\":"+Number(node,"GetAlpha").ToString("0.000",System.Globalization.CultureInfo.InvariantCulture)+",\"active\":"+((bool)Call(node,"IsUIActiveSelf")?"true":"false")+"}";
            }
            return result+"]}";
        }
        private static string NavigationStatus() {
            return "{\"minimap\":"+NavigationItemStatus(miniMapRoot)+",\"mission\":"+NavigationItemStatus(missionRoot)+",\"tracking\":"+NavigationItemStatus(trackingRoot)+"}";
        }
        private static void Report(double now) {
            if (now < nextReport) return; nextReport = now + .25;
            report = "{\"version\":\"hud.0.65-stop-recovery.1\",\"compatibility_mode\":\"" + ManagedCompatibility.Mode + "\",\"calls\":" + calls + ",\"managed_thread\":" + thread + ",\"stage\":\"" + stage + "\",\"gamepad\":" + gamepad.ToString().ToLowerInvariant() +
                    ",\"in_fight\":" + inFight.ToString().ToLowerInvariant() + ",\"combat_hidden\":" + combatHidden.ToString().ToLowerInvariant() +
                    ",\"opacity\":" + hudOpacity.ToString("0.000", System.Globalization.CultureInfo.InvariantCulture) + ",\"fade_seconds\":1.2" +
                    ",\"hide_mode\":"+hideMode+",\"custom_mask\":"+customMask+",\"hide_guidance\":"+(hideGuidance?"true":"false")+",\"navigation\":"+NavigationStatus()+
                    ",\"native_roots\":" + AlphaStatus() + ",\"party_visibility\":"+PartyStatus()+",\"corner_roots_hidden\":"+CornerAlphas.Count+
                    ",\"plot_clean_enabled\":"+(plotCleanEnabled?"true":"false")+",\"plot_roots_hidden\":"+PlotAlphas.Count+",\"plot_hotkeys_hidden\":"+plotHotkeysHidden+",\"before_show_calls\":"+beforeShowCalls+
                    ",\"team_items\":" + teamItems + ",\"wheel_items\":" + wheelItems + ",\"skills_bound\":"+skillsBound+",\"stopped\":"+stopped.ToString().ToLowerInvariant()+",\"formation_override\":"+formationOverride.ToString().ToLowerInvariant()+",\"errors\":" + errors + ",\"last_error\":\"" + Escape(lastError) + "\",\"visual_verified\":false}";
        }
        public static void Tick(int settings, double now) {
            TickCore(settings,now,null);
        }
        private static bool DialogueHidden(int settings) {
            int mode=(settings>>16)&3;
            if((settings&1)==0||mode<2)return false;
            return mode==2||(settings&(1<<15))!=0;
        }
        private static void TickCore(int settings, double now, object showing) {
            if(applying)return;
            int current = Thread.CurrentThread.ManagedThreadId;
            if (thread == 0) thread = current;
            if (thread != current) return;
            calls++;
            applying=true;
            try {
                if (!bound) Bind();
                object manager=Instance(uiManager);
                if(manager!=null&&(settings&1)!=0)HideCornerInfo(manager);else ReleaseCorners();
                Update(settings, now);
                UpdatePlotUi(manager,DialogueHidden(settings),showing);
            }
            catch (Exception ex) {
                errors++; lastError = (ex.InnerException ?? ex).GetType().Name + ": " + (ex.InnerException ?? ex).Message;
                Release(); stopped = true; stoppedAt = now; stage = "HUD_STOPPED_CAMERA_UNCHANGED";
            }
            finally { applying=false; }
            Report(now);
        }
    }
}
