using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace WuWaCamera {
    public static partial class ManagedViewGuard {
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate int Query(IntPtr pawn, IntPtr controller, float pitch, float yaw, float roll, float dt,
            out float acceptedPitch, out float acceptedYaw, out float acceptedRoll);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate void Observe(int result);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate int Follow(IntPtr pawn, IntPtr controller, float yaw, float dt, int complete);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate int Form(IntPtr pawn, IntPtr controller, IntPtr mesh, int visible);
        private static Query query;
        private static Observe observe;
        private static Follow follow;
        private static MethodInfo setPanelLook;
        private static object panelOwner;
        private static IntPtr panelPawn;
        private static float panelPitch, panelYaw;
        private static bool PanelOwnsLook(object owner, IntPtr pawn, object input) {
            // F11 owns mouse look even in water and during relative movement.
            // Player steering restrictions belong only to StablePlayerView.
            return pawn!=IntPtr.Zero && owner!=null && ReferenceEquals(panelOwner,owner) &&
                   input!=null && Read(input,"StateComp")!=null;
        }
        private static void HoldPanelAngles(IntPtr pawn, object currentArm, object desiredArm) {
            if (panelPawn != pawn) {
                panelPitch = (float)pitch.GetValue(currentArm);
                panelYaw = (float)yaw.GetValue(currentArm);
                if (!Finite(panelPitch) || !Finite(panelYaw)) return;
                panelPawn = pawn;
            }
            pitch.SetValue(currentArm, panelPitch);
            yaw.SetValue(currentArm, panelYaw);
            pitch.SetValue(desiredArm, panelPitch);
            yaw.SetValue(desiredArm, panelYaw);
        }
        private static void UpdatePanelLook(object next) {
            if (ReferenceEquals(next, panelOwner)) return;
            try { ChangePanelLook(next); }
            catch (TargetInvocationException) { observe(41); }
        }
        private static void ChangePanelLook(object next) {
            if (panelOwner != null) {
                if ((bool)Call(panelOwner, "IsValid"))
                    setPanelLook.Invoke(panelOwner, new object[] { false });
                panelOwner = null;
                panelPawn = IntPtr.Zero;
                if (follow != null) follow(IntPtr.Zero, IntPtr.Zero, 0, 0, 42);
            }
            if (next == null || !(bool)Call(next, "IsValid")) return;
            setPanelLook.Invoke(next, new object[] { true });
            panelOwner = next;
            if (follow != null) follow(IntPtr.Zero, (IntPtr)controllerPointer.GetValue(next), 0, 0, 42);
        }
        private static Form form;
        [StructLayout(LayoutKind.Sequential)]
        private struct ShoulderInput {
            public int Device,Position,Move,Flags;
            public float Dt,Pitch,Yaw,Roll,Forward,Right,LookX,LookY;
            public float Vx,Vy,Vz,Ux,Uy,Uz,X,Y,Z,Tx,Ty,Tz;
            public IntPtr Subject,Target;
            public float Sx,Sy,Sz,SEx,SEy,SEz,TCx,TCy,TCz,TEx,TEy,TEz;
            public int VehicleType,MotorSubState,DynamicFlags,SoarUpDown;
            public float VehicleSpeed,VehicleYaw,VehicleTurnRate,SoarTurnAngle;
        }
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate int ShoulderQuery(IntPtr pawn,IntPtr owner,ref ShoulderInput input,out float pitch,out float yaw);
        private static ShoulderQuery shoulderQuery;
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate int CinemaQuery(int operation,IntPtr pawn,IntPtr owner,out float fstop,out float distance,out float amount,out float radius);
        private static CinemaQuery cinemaQuery;
        private static MethodInfo applyDof,exitDof;
        private static PropertyInfo cameraActorProperty,cameraComponentProperty,postProcessProperty;
        private static FieldInfo dofPanning;
        private static PropertyInfo[] dofFields;
        private static object dofOwner,dofComponent,dofSettings;
        private static object[] dofOriginal;
        private static bool dofOwned,dofFailed,dofOriginalPanning;
        private static bool dofBindingsReady,dofCinema;
        private static Func<string,int> getCvarInt;
        private static Func<string,float> getCvarFloat;
        private static Action<string,float> setCvarFloat;
        private static bool fgCvarAvailable,fgCvarOwned;
        private static string fgCvarName;
        private static float fgCvarOriginal,fgCvarApplied;
        private static FieldInfo cinemaAnim,cinemaAnimRole;
        private static MemberInfo cinemaStand,cinemaSkill,cinemaPerformance;
        private static MethodInfo cinemaZoom;
        private static FieldInfo shoulderActor,shoulderState,shoulderMove,shoulderSkill,shoulderLocal,shoulderFollow;
        private static FieldInfo shoulderVelocity,shoulderVehicle,shoulderGuide,shoulderTarget,shoulderPoint,vectorX,vectorY,vectorZ;
        private static MethodInfo shoulderAxes,shoulderPosition,shoulderMovement,shoulderLocked,shoulderCurrentSkill,shoulderLocation,shoulderGuided,shoulderTargetInit,shoulderTargetValid;
        private static Func<bool> gamepadMode;
        private static FieldInfo shoulderVehicleActor,shoulderTargetEntity,shoulderDriver;
        private static MethodInfo shoulderVehicleType;
        private const int FrameRider = 1024;
        private static MethodInfo shoulderOwner,shoulderBounds,shoulderTargetComponent,shoulderSubjectLocation;
        private static Type shoulderCharacterType,shoulderBoundsVector;
        private static FieldInfo zoomController;
        private static bool zoomReady;
        private static FieldInfo cameraGravityUp;
        private static Type swimType;
        private static FieldInfo entityHandle, swimEntity, swimActor, swimMove, swimPoint, swimNormal, swimDepth, swimVolume;
        private static MethodInfo getSwim;
        private static FieldInfo swimTrace;
        private static FieldInfo cameraWaterPoint,waterExtraHeight,waterArmLocation;
        private static Type skeletalType;
        private static object foxComponent;
        private static IntPtr foxPawn;
        private static Action<object, float> original;
        private static Action<object> originalSprint;
        private static Func<object, float, object, object> originalCommand;
        private static Func<object, string, bool, bool> originalInputAction;
        private static readonly System.Collections.Generic.List<string> panelActions = new System.Collections.Generic.List<string>();
        private static PropertyInfo inputSettingsInstance, inputDistributeInstance;
        private static MethodInfo isInputKeyDown, isAllowZoomInput, isAllowMoveInput, inputActionKeyMap;
        private static bool quickAdjustBound, quickAdjustFailed, gamepadCycleL3WasDown;
        [ThreadStatic] private static bool inputActionReentered;
        [ThreadStatic] private static InputChordFilter inputChords;
        [DllImport("user32.dll")] private static extern IntPtr GetForegroundWindow();
        [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr window,out uint process);
        [DllImport("kernel32.dll")] private static extern uint GetCurrentProcessId();
        private static WeakReference activeCamera;
        private static Type sprintType;
        [ThreadStatic] private static bool sprintReentered;
        [ThreadStatic] private static bool commandReentered;
        private static Type cameraType;
        private static FieldInfo character, controller, current, desired, arm, pitch, yaw, roll, pawnPointer, controllerPointer;
        private static FieldInfo cameraInput;
        private static MethodInfo lookInput;
        private static FieldInfo lookYaw, lookPitch;
        private sealed class ConfiguredLookBinding {
            public Type CameraType;
            public FieldInfo CameraInputController, CharacterController;
            public FieldInfo GamepadInputRate, InputSpeedMax, SensitivityYawMin, SensitivityYawMax, SensitivityYawRange, SensitivityYawCurve;
            public FieldInfo SensitivityPitchMin, SensitivityPitchMax, SensitivityPitchRange, SensitivityPitchCurve;
            public FieldInfo MobileDensityYawScale, MobileDensityPitchScale;
            public PropertyInfo CameraModel, CameraBaseYawSensitivityInputModifier, CameraBasePitchSensitivityInputModifier;
            public PropertyInfo CameraAimingYawSensitivityInputModifier, CameraAimingPitchSensitivityInputModifier;
            public PropertyInfo InputYawScale, InputPitchScale, InfoInstance, CharacterModelInstance, SelfCenteredTimeDilation;
            public MethodInfo IsAiming, IsInGamepad, IsInTouch, IsInKeyBoard, GetCurrentValue;
        }
        private static ConfiguredLookBinding configuredLookBinding;
        private static MethodInfo toGravity,fromGravity,yawInGravity;
        private static object gravityRotation;
        private static bool heldGravity;
        private static WeakReference heldCamera;
        private static WeakReference idlePerformanceInput;
        private static bool idlePerformanceHeld;
        private static IntPtr heldPawn, heldOwner;
        private static float heldPitch, heldYaw;
        private static bool heldReady;
        private static Type animationType;
        private static Type animationEntityType;
        private static MethodInfo animationGetter;
        private static object rateAnimation,rateMesh;
        private static PropertyInfo rateOptimization;
        private static bool rateOwned,rateFaulted,poseReady;
        private static ulong poseFrame;
        private static int heldEpoch;
        private static bool faulted;
        private static object reverseInput, reverseMove, reverseState;
        private static IntPtr reversePawn;
        private static float reverseSpeed;
        private static bool reverseRequested;
        private static IntPtr followLastPawn;
        private static bool holdMoveFacing, explicitYawInput;
        private static long followSprintGraceUntil, followTransitionGraceUntil, followResumeRampUntil;
        private static bool followWasBlocked;
        [ThreadStatic] private static bool reentered;

        private static FieldInfo Field(Type type, string name) {
            for (Type t = type; t != null; t = t.BaseType) {
                FieldInfo field = t.GetField(name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly);
                if (field != null) return field;
            }
            throw new MissingFieldException(type.FullName, name);
        }
        public static void Initialize(IntPtr queryPointer, IntPtr observerPointer, IntPtr followPointer, IntPtr formPointer) {
            ManagedCompatibility.Verify();
            query = (Query)Marshal.GetDelegateForFunctionPointer(queryPointer, typeof(Query));
            observe = (Observe)Marshal.GetDelegateForFunctionPointer(observerPointer, typeof(Observe));
            follow = (Follow)Marshal.GetDelegateForFunctionPointer(followPointer, typeof(Follow));
            form = (Form)Marshal.GetDelegateForFunctionPointer(formPointer, typeof(Form));
            foreach (Assembly assembly in ManagedCompatibility.Assemblies) {
                Type info = assembly.GetType("CSharpScript.Core.Common.Info", false);
                if(info != null) {
                    PropertyInfo instance = info.GetProperty("Instance", BindingFlags.Static|BindingFlags.Public|BindingFlags.FlattenHierarchy);
                    MethodInfo isGamepad = info.GetMethod("IsInGamepad", Type.EmptyTypes);
                    if(instance == null || isGamepad == null || isGamepad.ReturnType != typeof(bool)) throw new InvalidOperationException("Input device contract changed");
                    gamepadMode = delegate { return (bool)isGamepad.Invoke(instance.GetValue(null, null), null); };
                }
                if (assembly.GetName().Name != "Aki.Game") continue;
                cameraType = assembly.GetType("FightCameraLogicComponent", true);
                sprintType = assembly.GetType("CharacterUnifiedStateComponent", true);
                swimType = assembly.GetType("CharacterSwimComponent", true);
                animationType = assembly.GetType("CharacterAnimationComponent", true);
            }
            foreach (Assembly assembly in ManagedCompatibility.Assemblies) if (assembly.GetName().Name == "UnrealEngine") skeletalType = assembly.GetType("UnrealEngine.USkeletalMeshComponent", true);
            if (cameraType == null) throw new InvalidOperationException("Camera contract absent");
            Bind(cameraType);
            AppDomain.CurrentDomain.SetData("WuWaCamera.ActiveCameraSource",typeof(ManagedViewGuard).GetField("activeCamera",BindingFlags.Static|BindingFlags.NonPublic));
            zoomReady=ManagedCompatibility.CheckCapability("ZOOM")=="PASS";
            if(!zoomReady)observe(38);
            try { BindSurface(swimType); } catch { getSwim = null; observe(12); }
        }
        public static void InitializeShoulder(IntPtr pointer) {
            if(ManagedCompatibility.CheckCapability("SHOULDER")!="PASS"){observe(39);return;}
            try {
                BindShoulder(cameraType);
                shoulderQuery=(ShoulderQuery)Marshal.GetDelegateForFunctionPointer(pointer,typeof(ShoulderQuery));
            }catch(Exception error){shoulderQuery=null;CapabilityCompatibility.Failed("SHOULDER",error);observe(39);}
        }
        public static void InitializeCinema(IntPtr pointer) {
            cinemaQuery=(CinemaQuery)Marshal.GetDelegateForFunctionPointer(pointer,typeof(CinemaQuery));
            try { BindForegroundCvar(ManagedCompatibility.Assemblies[2]); }
            catch(InvalidOperationException error){SensoryFailure("CVar","engine unavailable",error);}
            try {
                Type nullable=typeof(float?);
                applyDof=cameraType.GetMethod("ApplyDepthOfField",BindingFlags.Public|BindingFlags.Instance,null,
                    new Type[]{nullable,nullable,nullable,nullable},null);
                exitDof=cameraType.GetMethod("ExitDepthOfField",Type.EmptyTypes);
                if(applyDof==null||exitDof==null||applyDof.ReturnType!=typeof(void)||exitDof.ReturnType!=typeof(void)||exitDof.IsStatic){
                    dofFailed=true;return;
                }
                cameraActorProperty=cameraType.GetProperty("CameraActor");
                cameraComponentProperty=cameraActorProperty.PropertyType.GetProperty("CameraComponent");
                postProcessProperty=cameraComponentProperty.PropertyType.GetProperty("PostProcessSettings");
                dofPanning=Field(cameraType,"IsEnablePanning");
                string[] names={"DepthOfFieldFstop","DepthOfFieldFocalDistance","DepthOfFieldDepthBlurAmount","DepthOfFieldDepthBlurRadius"};
                dofFields=new PropertyInfo[8];
                for(int i=0;i<names.Length;i++){
                    dofFields[i*2]=postProcessProperty.PropertyType.GetProperty(names[i]);
                    dofFields[i*2+1]=postProcessProperty.PropertyType.GetProperty("bOverride_"+names[i]);
                    if(dofFields[i*2]==null||dofFields[i*2].PropertyType!=typeof(float)||!dofFields[i*2].CanWrite||
                       dofFields[i*2+1]==null||dofFields[i*2+1].PropertyType!=typeof(bool)||!dofFields[i*2+1].CanWrite){
                        dofFailed=true;return;
                    }
                }
                dofBindingsReady=true;
            }catch{dofFailed=true;}
        }
        private static void BindForegroundCvar(Assembly engine){
            fgCvarAvailable=false;
            getCvarFloat=null;
            setCvarFloat=null;
            try{
                const BindingFlags flags=BindingFlags.Public|BindingFlags.Static;
                Type system=engine.GetType("UnrealEngine.UKismetSystemLibrary",true);
                Type kuro=engine.GetType("UnrealEngine.UKuroStaticLibrary",true);
                Type[] name={typeof(string)};
                getCvarFloat=(Func<string,float>)Delegate.CreateDelegate(typeof(Func<string,float>),
                    system.GetMethod("GetConsoleVariableFloatValue",flags,null,name,null));
                setCvarFloat=(Action<string,float>)Delegate.CreateDelegate(typeof(Action<string,float>),
                    kuro.GetMethod("SetConsoleVariableWithCurrentPriority_Float",flags,null,new Type[]{typeof(string),typeof(float)},null));
                getCvarInt=(Func<string,int>)Delegate.CreateDelegate(typeof(Func<string,int>),
                    system.GetMethod("GetConsoleVariableIntValue",flags,null,name,null));
                fgCvarAvailable=true;
            }catch(Exception error){SensoryFailure("CVar","binding failed",error);}
        }
        private static void AcquireForegroundCvar(bool cinema){
            if(!fgCvarAvailable||fgCvarOwned)return;
            try{
                string name=getCvarInt("r.DOF.UseUE5")!=0?"r.DOF.UE5.Kernel.MaxForegroundRadius":"r.DOF.Kernel.MaxForegroundRadius";
                float original=getCvarFloat(name);
                if(!Finite(original)||original<0)return;
                if(original<=.0001f)return;
                fgCvarName=name;
                fgCvarOriginal=original;
                // Suppress foreground smearing of the player body and framed subject.
                fgCvarApplied=0f;
                fgCvarOwned=true;
                setCvarFloat(name,fgCvarApplied);
            }catch{
                fgCvarAvailable=false;
                ReleaseForegroundCvar();
            }
        }
        private static void ReleaseForegroundCvar(){
            if(!fgCvarOwned)return;
            fgCvarOwned=false;
            try{
                if(Math.Abs(getCvarFloat(fgCvarName)-fgCvarApplied)<=0.0005f)
                    setCvarFloat(fgCvarName,fgCvarOriginal);
            }catch{fgCvarAvailable=false;}
        }
        private static object CinemaComponent(object camera){
            object actor=cameraActorProperty.GetValue(camera,null);
            return actor==null?null:cameraComponentProperty.GetValue(actor,null);
        }
        private static void CinemaNotice(int operation){
            if(cinemaQuery==null)return;
            float unused;
            cinemaQuery(operation,IntPtr.Zero,IntPtr.Zero,out unused,out unused,out unused,out unused);
        }
        public static void ReleaseCinema(){
            if(!dofCinema)return;
            if(!RestoreDof())dofFailed=true;
            CinemaNotice(2);
        }
        private static bool RestoreDof(){
            if(!dofOwned)return true;
            ReleaseForegroundCvar();
            dofOwned=dofCinema=false;
            bool restored=true;
            try {
                if(ReferenceEquals(CinemaComponent(dofOwner),dofComponent))exitDof.Invoke(dofOwner,null);
            }catch{restored=false;}
            for(int i=0;i<dofFields.Length;i++){
                try{dofFields[i].SetValue(dofSettings,dofOriginal[i],null);}catch{restored=false;}
            }
            try{dofPanning.SetValue(dofOwner,dofOriginalPanning);}catch{restored=false;}
            dofOwner=dofComponent=dofSettings=null;dofOriginal=null;
            return restored;
        }
        private static bool WriteDof(object camera,bool cinema,float fstop,float distance,float amount,float radius){
            object component=CinemaComponent(camera);
            if(dofOwned&&(!ReferenceEquals(dofOwner,camera)||!ReferenceEquals(dofComponent,component)||dofCinema!=cinema)){
                if(dofCinema)ReleaseCinema();
                else if(!RestoreDof())SensoryLog("[FP_Sensory][DoF] restore failed during camera handoff");
            }
            if(component==null||(cinema&&dofFailed))return false;
            if(!dofOwned){
                object settings=postProcessProperty.GetValue(component,null);
                if(settings==null)return false;
                object[] saved=new object[dofFields.Length];
                for(int i=0;i<saved.Length;i++)saved[i]=dofFields[i].GetValue(settings,null);
                dofOriginalPanning=(bool)dofPanning.GetValue(camera);
                dofOwner=camera;dofComponent=component;dofSettings=settings;dofOriginal=saved;dofOwned=true;dofCinema=cinema;
                if(cinema)CinemaNotice(1);
                if(dofOriginalPanning)dofPanning.SetValue(camera,false);
                AcquireForegroundCvar(cinema);
            }
            applyDof.Invoke(camera,new object[]{fstop,distance,amount,radius});
            return true;
        }
        private static bool TickCinema(object camera,IntPtr pawn,IntPtr owner){
            if(cinemaQuery==null)return false;
            float fstop,distance,amount,radius;
            int state=cinemaQuery(0,pawn,owner,out fstop,out distance,out amount,out radius);
            if(state!=1){if(state<0||ReferenceEquals(camera,dofOwner))ReleaseCinema();return false;}
            if(dofFailed)return true;
            try{
                WriteDof(camera,true,fstop,distance,amount,radius);
            }catch{dofFailed=true;ReleaseCinema();}
            return true;
        }
        public static string CompatibilityReport(){return CapabilityCompatibility.Report();}
        private static MethodInfo Getter(Type type,string name){
            MethodInfo method=type.GetMethod("get_"+name,BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic,null,Type.EmptyTypes,null);
            if(method==null)throw new MissingMethodException(type.FullName,name);return method;
        }
        private static void BindShoulder(Type type){
            Type input=cameraInput.FieldType;
            shoulderActor=Field(input,"ActorComp");shoulderState=Field(input,"StateComp");shoulderMove=Field(input,"MoveComp");shoulderSkill=Field(input,"SkillComponent");
            shoulderLocal=Field(input,CapabilityCompatibility.InputSpaceField);shoulderFollow=Field(input,"InCameraFollowInput");
            shoulderAxes=input.GetMethod("GetMoveVectorCache",Type.EmptyTypes);
            shoulderPosition=Getter(shoulderState.FieldType,"PositionState");shoulderMovement=Getter(shoulderState.FieldType,"MoveState");
            shoulderLocked=Getter(shoulderMove.FieldType,"LockedRotation");shoulderCurrentSkill=Getter(shoulderSkill.FieldType,"CurrentSkill");
            shoulderLocation=Getter(shoulderActor.FieldType,"ActorLocationProxy");
            shoulderVelocity=Field(type,"PlayerVelocity");shoulderVehicle=Field(type,"EnableFocusOnVehicle");shoulderGuide=Field(type,"CameraGuideController");
            shoulderGuided=Getter(shoulderGuide.FieldType,"ForceUsingCameraGuideParameters");
            shoulderTarget=Field(type,"TargetEntity");shoulderPoint=Field(type,"TargetLocation");
            shoulderTargetInit=Getter(shoulderTarget.FieldType,"IsInit");shoulderTargetValid=Getter(type,"IsTargetLocationValid");
            Type vector=shoulderVelocity.FieldType;vectorX=Field(vector,"X");vectorY=Field(vector,"Y");vectorZ=Field(vector,"Z");
            Assembly game=type.Assembly;
            shoulderCharacterType=game.GetType("CharacterActorComponent",true);
            shoulderVehicleActor=Field(type,"VehicleActorComponent");
            shoulderDriver=Field(type,"CharacterDriveVehicleComponent");
            shoulderVehicleType=Getter(shoulderDriver.FieldType,"VehicleTypeInt");
            shoulderTargetEntity=Field(shoulderTarget.FieldType,"Entity");
            shoulderTargetComponent=shoulderTargetEntity.FieldType.GetMethod("GetComponent",new Type[]{typeof(Type)});
            shoulderOwner=Getter(game.GetType("BaseActorComponent",true),"Owner");
            shoulderSubjectLocation=Getter(game.GetType("BaseActorComponent",true),"ActorLocationProxy");
            Type actorType=shoulderOwner.ReturnType;
            shoulderBoundsVector=actorType.Assembly.GetType("UnrealEngine.FVector",true);
            shoulderBounds=actorType.GetMethod("GetActorBounds",new Type[]{typeof(bool),shoulderBoundsVector.MakeByRefType(),shoulderBoundsVector.MakeByRefType(),typeof(bool)});
            if(shoulderTargetComponent==null||shoulderBounds==null)throw new InvalidOperationException("Shoulder bounds contract changed");
            if(shoulderAxes==null||shoulderAxes.ReturnType!=vector||shoulderLocation.ReturnType!=vector||cameraGravityUp.FieldType!=vector||shoulderPoint.FieldType!=vector)
                throw new InvalidOperationException("Shoulder vector contract changed");
            try{
                cinemaZoom=input.GetMethod("GetZoomInput",Type.EmptyTypes);
                cinemaAnim=Field(shoulderMove.FieldType,"AnimComp");
                cinemaAnimRole=Field(cinemaAnim.FieldType,"MainAnimInstanceRole");
                const BindingFlags members=BindingFlags.Public|BindingFlags.NonPublic|BindingFlags.Instance;
                Type role=cinemaAnimRole.FieldType;
                cinemaStand=(MemberInfo)role.GetProperty("bStateStand",members)??role.GetField("bStateStand",members);
                cinemaSkill=(MemberInfo)role.GetProperty("bStateSkill",members)??role.GetField("bStateSkill",members);
                cinemaPerformance=(MemberInfo)role.GetProperty("bPerformance",members)??role.GetField("bPerformance",members);
            }catch(MissingFieldException){cinemaAnimRole=null;}
        }
        private static bool CinemaFlag(object role,MemberInfo member,string name){
            FieldInfo field=member as FieldInfo;
            PropertyInfo property=member as PropertyInfo;
            return (bool)(field!=null?field.GetValue(role):property!=null?property.GetValue(role,null):Member(role,name));
        }
        private static void SampleCinemaFlags(object input,object move,bool currentSkill,ref ShoulderInput sample){
            if(currentSkill)sample.Flags|=8192;
            // Only standing ground poses can start the director.
            if(sample.Position!=0||cinemaAnimRole==null)return;
            try{
                object animation=cinemaAnim.GetValue(move),role=animation==null?null:cinemaAnimRole.GetValue(animation);
                if(role==null)return;
                if(CinemaFlag(role,cinemaPerformance,"bPerformance"))sample.Flags|=16384;
                if(CinemaFlag(role,cinemaSkill,"bStateSkill"))sample.Flags|=8192;
                if(cinemaZoom!=null&&Math.Abs(Convert.ToSingle(cinemaZoom.Invoke(input,null)))>.001f)sample.Flags|=32768;
                if(sample.Move==1&&CinemaFlag(role,cinemaStand,"bStateStand"))sample.Flags|=4096;
            }catch{sample.Flags&=~4096;}
        }
        private static float Coordinate(object value,FieldInfo axis){return Convert.ToSingle(axis.GetValue(value));}
        private static float RelativeCoordinate(object point,object origin,FieldInfo axis){return (float)(Convert.ToDouble(axis.GetValue(point))-Convert.ToDouble(axis.GetValue(origin)));}
        private static bool ShoulderBounds(object component,out IntPtr pointer,out float x,out float y,out float z,out float ex,out float ey,out float ez){
            pointer=IntPtr.Zero;x=y=z=ex=ey=ez=0;
            if(component==null)return false;
            object owner=shoulderOwner.Invoke(component,null);
            if(owner==null)return false;
            object[] args={true,Activator.CreateInstance(shoulderBoundsVector),Activator.CreateInstance(shoulderBoundsVector),false};
            shoulderBounds.Invoke(owner,args);
            x=Convert.ToSingle(Read(args[1],"X"));y=Convert.ToSingle(Read(args[1],"Y"));z=Convert.ToSingle(Read(args[1],"Z"));
            ex=Convert.ToSingle(Read(args[2],"X"));ey=Convert.ToSingle(Read(args[2],"Y"));ez=Convert.ToSingle(Read(args[2],"Z"));
            if(!Finite(x)||!Finite(y)||!Finite(z)||!Finite(ex)||!Finite(ey)||!Finite(ez)||ex<=0||ey<=0||ez<=0)return false;
            pointer=(IntPtr)Read(owner,"_NativePtr");return pointer!=IntPtr.Zero;
        }
        private static void SampleShoulder(object camera,IntPtr pawn,IntPtr owner,float dt,bool normal,ref float p,ref float y,float r,bool lookOnly=false){
            if(shoulderQuery==null)return;
            float previousPitch=p,previousYaw=y;
            try{SampleShoulderCore(camera,pawn,owner,dt,normal,ref p,ref y,r,lookOnly);}
            catch(Exception error){p=previousPitch;y=previousYaw;shoulderQuery=null;CapabilityCompatibility.Failed("SHOULDER",error);observe(39);}
        }
        private static void SampleShoulderCore(object camera,IntPtr pawn,IntPtr owner,float dt,bool normal,ref float p,ref float y,float r,bool lookOnly){
            ShoulderInput probe=new ShoulderInput();probe.Dt=dt;probe.Flags=0x40000000;float probePitch,probeYaw;
            if(shoulderQuery(pawn,owner,ref probe,out probePitch,out probeYaw)!=1)return;
            object input=cameraInput.GetValue(camera);if(input==null)return;
            object actor=shoulderActor.GetValue(input),state=shoulderState.GetValue(input),move=shoulderMove.GetValue(input),skill=shoulderSkill.GetValue(input);
            if(actor==null||state==null||move==null)return;
            ShoulderInput sample=new ShoulderInput();
            sample.MotorSubState=-1;sample.SoarUpDown=1;
            sample.Device=gamepadMode!=null&&gamepadMode()?1:0;
            sample.Position=Convert.ToInt32(shoulderPosition.Invoke(state,null));sample.Move=Convert.ToInt32(shoulderMovement.Invoke(state,null));
            sample.Dt=dt;sample.Pitch=p;sample.Yaw=y;sample.Roll=r;
            bool inFollow=(bool)shoulderFollow.GetValue(input);
            bool guided=(bool)shoulderGuided.Invoke(shoulderGuide.GetValue(camera),null);
            if(inFollow&&!guided)sample.DynamicFlags|=TraversalCameraSignals.CameraFollowOnly;
            if(lookOnly){
                sample.Flags=512;
                if(normal)sample.Flags|=16;
                if(inFollow||guided)sample.Flags|=32;
                if((bool)shoulderVehicle.GetValue(camera))sample.Flags|=8;
                object lockedTarget=shoulderTarget.GetValue(camera);
                if(lockedTarget!=null&&(bool)shoulderTargetInit.Invoke(lockedTarget,null)&&(bool)shoulderTargetValid.Invoke(camera,null))sample.Flags|=1;
                ShoulderInput lookScope=new ShoulderInput();lookScope.Dt=dt;lookScope.Flags=0x20000000;
                if(shoulderQuery(pawn,owner,ref lookScope,out probePitch,out probeYaw)==1){
                    sample.Flags|=2048;
                    try{
                        object lookAxes=lookInput.Invoke(input,null);
                        sample.LookX=(float)lookYaw.GetValue(lookAxes);sample.LookY=(float)lookPitch.GetValue(lookAxes);
                    }catch{sample.LookX=sample.LookY=0;ReportConfiguredLookError();}
                    float yawDelta,pitchDelta;
                    CalculateConfiguredLookDelta(camera,dt,sample.LookX,sample.LookY,out yawDelta,out pitchDelta);
                    sample.Vx=yawDelta;sample.Vy=pitchDelta;
                }else if(sample.Position==6){
                    object lookAxes=lookInput.Invoke(input,null);
                    sample.LookX=(float)lookYaw.GetValue(lookAxes);sample.LookY=(float)lookPitch.GetValue(lookAxes);
                }
                shoulderQuery(pawn,owner,ref sample,out probePitch,out probeYaw);
                return;
            }
            object axes=shoulderAxes.Invoke(input,null),look=lookInput.Invoke(input,null),velocity=shoulderVelocity.GetValue(camera),up=cameraGravityUp.GetValue(camera),location=shoulderLocation.Invoke(actor,null);
            sample.Forward=Coordinate(axes,vectorX);sample.Right=Coordinate(axes,vectorY);sample.LookX=(float)lookYaw.GetValue(look);sample.LookY=(float)lookPitch.GetValue(look);
            sample.Vx=Coordinate(velocity,vectorX);sample.Vy=Coordinate(velocity,vectorY);sample.Vz=Coordinate(velocity,vectorZ);
            sample.Ux=Coordinate(up,vectorX);sample.Uy=Coordinate(up,vectorY);sample.Uz=Coordinate(up,vectorZ);
            // Subject displacement is zero unless a distinct riding subject is available.
            if(normal)sample.Flags|=16;
            if(CapabilityCompatibility.LocalInput(shoulderLocal.GetValue(input)))sample.Flags|=2;
            if(inFollow||guided)sample.Flags|=32;
            object activeSkill=skill==null?null:shoulderCurrentSkill.Invoke(skill,null);
            bool currentSkill=activeSkill!=null;
            if(TraversalCameraSignals.StuntSkill(activeSkill))sample.DynamicFlags|=TraversalCameraSignals.MechStunt;
            if((bool)shoulderLocked.Invoke(move,null)||currentSkill)sample.Flags|=4;
            if(cinemaQuery!=null)SampleCinemaFlags(input,move,currentSkill,ref sample);
            object vehicle=shoulderVehicleActor.GetValue(camera);
            bool riding=(bool)shoulderVehicle.GetValue(camera)||sample.Position==5;
            if(riding)sample.Flags|=8;
            object driver=riding?shoulderDriver.GetValue(camera):null;
            int vehicleType=0;
            try{if(driver!=null)vehicleType=Convert.ToInt32(shoulderVehicleType.Invoke(driver,null));}catch{}
            sample.VehicleType=vehicleType;
            TraversalCameraSignals.Sample traversal=TraversalCameraSignals.ReadSample(camera,input,sample.Position,sample.Move,vehicleType);
            sample.MotorSubState=traversal.MotorSubState;sample.SoarUpDown=traversal.SoarUpDown;
            sample.DynamicFlags|=traversal.Flags&~TraversalCameraSignals.CameraFollowOnly;
            sample.VehicleSpeed=traversal.Speed;sample.VehicleYaw=traversal.Yaw;
            sample.VehicleTurnRate=traversal.TurnRate;sample.SoarTurnAngle=traversal.SoarTurn;
            if(traversal.HasVector){sample.Vx=traversal.Vx;sample.Vy=traversal.Vy;sample.Vz=traversal.Vz;}
            bool frameRider=vehicleType==1||vehicleType==2; // Gongduola and AutoMoveGongduola.
            if(frameRider)sample.Flags|=FrameRider;
            object subject=riding&&!frameRider?vehicle:actor;
            bool subjectBounds=false;
            if(vehicleType==6){
                try{subjectBounds=SampleShoulderSubject(subject,location,true,ref sample);}catch{}
                if(!subjectBounds){
                    sample.Subject=IntPtr.Zero;sample.X=sample.Y=sample.Z=0;
                    sample.Sx=sample.Sy=sample.Sz=sample.SEx=sample.SEy=sample.SEz=0;
                }
            }else subjectBounds=SampleShoulderSubject(subject,location,riding&&!frameRider,ref sample);
            if(subjectBounds)sample.Flags|=64;
            object target=shoulderTarget.GetValue(camera);
            if(target!=null&&(bool)shoulderTargetInit.Invoke(target,null)&&(bool)shoulderTargetValid.Invoke(camera,null)){
                object point=shoulderPoint.GetValue(camera);sample.Tx=RelativeCoordinate(point,location,vectorX);sample.Ty=RelativeCoordinate(point,location,vectorY);sample.Tz=RelativeCoordinate(point,location,vectorZ);sample.Flags|=1;
                object targetEntity=shoulderTargetEntity.GetValue(target);
                object targetActor=targetEntity==null?null:shoulderTargetComponent.Invoke(targetEntity,new object[]{shoulderCharacterType});
                if(ShoulderBounds(targetActor,out sample.Target,out sample.TCx,out sample.TCy,out sample.TCz,out sample.TEx,out sample.TEy,out sample.TEz))sample.Flags|=128;
            }
            float acceptedPitch,acceptedYaw;
            if(shoulderQuery(pawn,owner,ref sample,out acceptedPitch,out acceptedYaw)==1){
                if(!Finite(acceptedPitch)||!Finite(acceptedYaw))throw new InvalidOperationException("Shoulder accepted rotation is nonfinite");
                p=acceptedPitch;y=acceptedYaw;
            }
        }
        private static bool SampleShoulderSubject(object subject,object location,bool riding,ref ShoulderInput sample){
            if(!ShoulderBounds(subject,out sample.Subject,out sample.Sx,out sample.Sy,out sample.Sz,out sample.SEx,out sample.SEy,out sample.SEz))return false;
            if(!riding)return true;
            object origin=shoulderSubjectLocation.Invoke(subject,null);
            sample.X=RelativeCoordinate(origin,location,vectorX);sample.Y=RelativeCoordinate(origin,location,vectorY);sample.Z=RelativeCoordinate(origin,location,vectorZ);
            return Finite(sample.X)&&Finite(sample.Y)&&Finite(sample.Z);
        }
        private static void BindSurface(Type type) {
            entityHandle = Field(cameraType, "CharacterEntityHandle");
            swimEntity = Field(entityHandle.FieldType, "Entity");
            getSwim = swimEntity.FieldType.GetMethod("GetComponent", new Type[] { typeof(Type) });
            swimActor = Field(type, "ActorComp"); swimMove = Field(type, "MoveComp");
            swimPoint = Field(type, "TempSwimImpactPoint"); swimNormal = Field(type, "TempSwimNormalPoint");
            swimDepth = Field(type, "Depth"); swimVolume = Field(type, "WaterVolume");
            swimTrace = Field(type,"WaterTrace");
            cameraWaterPoint=Field(type,"TempWaterImpactPoint");waterExtraHeight=Field(cameraType,"CollisionAdditionalHeightInWater");waterArmLocation=Field(current.FieldType,"ArmLocation");
            if (getSwim == null || swimDepth.FieldType != typeof(float) || swimVolume.FieldType != typeof(bool))
                throw new InvalidOperationException("Swim surface contract changed");
        }
        private static object ArrayAt(object array,int index) { return array.GetType().GetMethod("Get",new Type[]{typeof(int)}).Invoke(array,new object[]{index}); }
        private static IntPtr WaterActor(object swim,object point) {
            object trace=swimTrace.GetValue(swim);if(trace==null)return IntPtr.Zero;
            object hit=Member(trace,"HitResult");if(hit==null||!(bool)Member(hit,"bBlockingHit"))return IntPtr.Zero;
            int count=Convert.ToInt32(Call(hit,"GetHitCount"));if(count<1||count>32)return IntPtr.Zero;
            object actors=Member(hit,"Actors"),xs=Member(hit,"ImpactPointX_Array"),ys=Member(hit,"ImpactPointY_Array"),zs=Member(hit,"ImpactPointZ_Array"),nz=Member(hit,"ImpactNormalZ_Array");
            double px=Convert.ToDouble(Member(point,"X")),py=Convert.ToDouble(Member(point,"Y")),pz=Convert.ToDouble(Member(point,"Z"));
            IntPtr found=IntPtr.Zero;
            for(int i=0;i<count;i++){
                double dx=Convert.ToDouble(ArrayAt(xs,i))-px,dy=Convert.ToDouble(ArrayAt(ys,i))-py,dz=Convert.ToDouble(ArrayAt(zs,i))-pz;
                if(!(dx*dx+dy*dy+dz*dz<=0.0625)||Convert.ToDouble(ArrayAt(nz,i))<0.5)continue;
                object weak=ArrayAt(actors,i);
                MethodInfo valid=weak.GetType().GetMethod("IsValid",new Type[]{typeof(bool),typeof(bool)});
                if(valid==null||!(bool)valid.Invoke(weak,new object[]{false,false}))continue;
                object actor=Call(weak,"Get");if(actor==null)continue;IntPtr pointer=(IntPtr)Read(actor,"_NativePtr");
                if(found!=IntPtr.Zero&&pointer!=found)return IntPtr.Zero;found=pointer;
            }
            return found;
        }
        private static void SampleSurface(object camera, IntPtr pawn, IntPtr owner, float dt) {
            if (follow == null) return;
            bool valid = false; float height = 0;IntPtr waterActor=IntPtr.Zero;float waterStart=float.NaN;
            try {
                if (getSwim != null && Finite(dt) && dt > 0 && dt <= 0.25f) {
                    object input = cameraInput.GetValue(camera), handle = entityHandle.GetValue(camera);
                    object entity = handle == null || !(bool)Member(handle, "IsInit") ? null : swimEntity.GetValue(handle);
                    object swim = entity == null ? null : getSwim.Invoke(entity, new object[] { swimType });
                    if (input != null && swim != null && !CapabilityCompatibility.LocalInput(Read(input,CapabilityCompatibility.InputSpaceField)) && !(bool)Read(input, "InCameraFollowInput") &&
                        ReferenceEquals(swimActor.GetValue(swim), Read(input, "ActorComp")) && ReferenceEquals(swimMove.GetValue(swim), Read(input, "MoveComp"))) {
                        object actor = swimActor.GetValue(swim), move = swimMove.GetValue(swim);
                        object point = swimPoint.GetValue(swim), normal = swimNormal.GetValue(swim);
                        float depth = (float)swimDepth.GetValue(swim);
                        // The game sets Depth=2 after a successful upward surface trace when a fast stroke submerges the capsule.
                        if (point != null && normal != null && depth > 0 && depth <= 2.001f && ((bool)swimVolume.GetValue(swim) || depth == 2) &&
                            (bool)Member(move, "IsStandardGravity") && (IntPtr)Read(Member(actor, "Actor"), "_NativePtr") == pawn) {
                            double z = Convert.ToDouble(Member(point, "Z")), nz = Convert.ToDouble(Member(normal, "Z"));
                            object root = Member(actor, "ActorLocationProxy");
                            double dx = Convert.ToDouble(Member(point, "X")) - Convert.ToDouble(Member(root, "X"));
                            double dy = Convert.ToDouble(Member(point, "Y")) - Convert.ToDouble(Member(root, "Y"));
                            double dz = z - Convert.ToDouble(Member(root, "Z"));
                            valid = !double.IsNaN(z) && !double.IsInfinity(z) && Math.Abs(z) <= 1000000 &&
                                nz >= 0.5 && nz <= 1.001 && dx * dx + dy * dy <= 160 * 160 && Math.Abs(dz) <= 160;
                            if (valid) {
                                height = (float)dz;try {waterActor=WaterActor(swim,point);}catch{observe(16);}
                                double rootZ=Convert.ToDouble(Member(root,"Z")),cameraSurface=z;
                                object water=cameraWaterPoint.GetValue(swim);
                                if(water!=null){double wz=Convert.ToDouble(Member(water,"Z"));if(!double.IsNaN(wz)&&Math.Abs(wz-rootZ)<=160)cameraSurface=Math.Max(cameraSurface,wz);}
                                float extra=Convert.ToSingle(waterExtraHeight.GetValue(camera));
                                object virtualCamera=current.GetValue(camera),armLocation=virtualCamera==null?null:waterArmLocation.GetValue(virtualCamera);
                                if(Finite(extra)&&extra>=0&&extra<=200){
                                    double start=Math.Max(0,cameraSurface-rootZ+Math.Max(8,extra));
                                    if(armLocation!=null){double armZ=Convert.ToDouble(Member(armLocation,"Z"));if(!double.IsNaN(armZ)&&Math.Abs(armZ-rootZ)<=200)start=Math.Max(start,armZ-rootZ);}
                                    if(start<=200)waterStart=(float)start;
                                }
                            }
                        }
                    }
                }
            } catch { observe(12); }
            // Always invalidate a previous observation when this character has no current surface hit.
            if(valid&&Finite(waterStart))follow(pawn,owner,waterStart,dt,35);
            if(form!=null)form(pawn,owner,valid?waterActor:IntPtr.Zero,16);
            follow(pawn, owner, height, dt, valid ? 33 : 34);
        }
        private static void Bind(Type type) {
            character = Field(type, "Character"); controller = Field(type, "CharacterController");
            setPanelLook = controller.FieldType.GetMethod("SetIgnoreLookInput", new Type[] { typeof(bool) });
            cameraGravityUp = Field(type, "GravityUp");
            cameraInput = Field(type, "CharacterInputComponent");
            zoomController = Field(type, "CameraInputController");
            lookInput = cameraInput.FieldType.GetMethod("GetCameraInput", BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic, null, Type.EmptyTypes, null);
            if (lookInput == null || !lookInput.ReturnType.IsValueType) throw new InvalidOperationException("Camera input contract changed");
            lookYaw = lookInput.ReturnType.GetField("Item1"); lookPitch = lookInput.ReturnType.GetField("Item2");
            if (lookYaw == null || lookPitch == null || lookYaw.FieldType != typeof(float) || lookPitch.FieldType != typeof(float)) throw new InvalidOperationException("Camera axes contract changed");
            current = Field(type, "CurrentCamera"); desired = Field(type, "DesiredCamera");
            if (current.FieldType != desired.FieldType) throw new InvalidOperationException("Camera type mismatch");
            arm = Field(current.FieldType, "ArmRotation");
            pitch = Field(arm.FieldType, "Pitch"); yaw = Field(arm.FieldType, "Yaw"); roll = Field(arm.FieldType, "Roll");
            Type utility=type.Assembly.GetType("CSharpScript.Game.Camera.CameraUtility",true);
            Type[] rotations=new Type[]{arm.FieldType,arm.FieldType};
            toGravity=utility.GetMethod("GetRotatorInGravity",rotations);
            fromGravity=utility.GetMethod("SetRotatorInGravity",rotations);
            yawInGravity=utility.GetMethod("GetYawInGravity",new Type[]{arm.FieldType});
            gravityRotation=Activator.CreateInstance(arm.FieldType);
            if (pitch.FieldType != typeof(float) || yaw.FieldType != typeof(float) || roll.FieldType != typeof(float) || arm.FieldType.IsValueType)
                throw new InvalidOperationException("Rotation layout mismatch");
            pawnPointer = Field(character.FieldType, "_NativePtr"); controllerPointer = Field(controller.FieldType, "_NativePtr");
            if (pawnPointer.FieldType != typeof(IntPtr) || controllerPointer.FieldType != typeof(IntPtr)) throw new InvalidOperationException("Native identity layout mismatch");
        }
        private static PropertyInfo RequiredProperty(Type type,string name,BindingFlags scope){
            for(Type t=type;t!=null;t=t.BaseType){
                PropertyInfo property=t.GetProperty(name,scope|BindingFlags.DeclaredOnly);
                if(property!=null)return property;
            }
            throw new MissingMemberException(type.FullName,name);
        }
        private static MethodInfo RequiredMethod(Type type,string name,Type[] parameters){
            MethodInfo method=type.GetMethod(name,BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic,null,parameters,null);
            if(method==null)throw new MissingMethodException(type.FullName,name);return method;
        }
        private static Type LoadedType(string fullName){
            foreach(Assembly assembly in ManagedCompatibility.Assemblies){
                Type type=assembly.GetType(fullName,false);if(type!=null)return type;
            }
            throw new TypeLoadException(fullName);
        }
        private static ConfiguredLookBinding BindConfiguredLook(Type type){
            ConfiguredLookBinding cached=configuredLookBinding;
            if(cached!=null&&cached.CameraType==type)return cached;
            ConfiguredLookBinding value=new ConfiguredLookBinding();value.CameraType=type;
            value.CameraInputController=Field(type,"CameraInputController");value.CharacterController=Field(type,"CharacterController");
            Type inputType=value.CameraInputController.FieldType;
            value.GamepadInputRate=Field(inputType,"GamepadInputRate");value.InputSpeedMax=Field(inputType,"InputSpeedMax");
            value.SensitivityYawMin=Field(inputType,"SensitivityYawMin");value.SensitivityYawMax=Field(inputType,"SensitivityYawMax");
            value.SensitivityYawRange=Field(inputType,"SensitivityYawRange");value.SensitivityYawCurve=Field(inputType,"SensitivityYawCurve");
            value.SensitivityPitchMin=Field(inputType,"SensitivityPitchMin");value.SensitivityPitchMax=Field(inputType,"SensitivityPitchMax");
            value.SensitivityPitchRange=Field(inputType,"SensitivityPitchRange");value.SensitivityPitchCurve=Field(inputType,"SensitivityPitchCurve");
            value.MobileDensityYawScale=Field(inputType,"MobileDensityYawScale");value.MobileDensityPitchScale=Field(inputType,"MobileDensityPitchScale");
            value.CameraModel=RequiredProperty(inputType,"CameraModel",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);
            value.IsAiming=RequiredMethod(inputType,"get_IsAiming",Type.EmptyTypes);
            value.IsInGamepad=RequiredMethod(inputType,"IsInGamepad",Type.EmptyTypes);
            value.IsInTouch=RequiredMethod(inputType,"IsInTouch",Type.EmptyTypes);
            Type modelType=value.CameraModel.PropertyType;
            value.CameraBaseYawSensitivityInputModifier=RequiredProperty(modelType,"CameraBaseYawSensitivityInputModifier",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);
            value.CameraBasePitchSensitivityInputModifier=RequiredProperty(modelType,"CameraBasePitchSensitivityInputModifier",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);
            value.CameraAimingYawSensitivityInputModifier=RequiredProperty(modelType,"CameraAimingYawSensitivityInputModifier",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);
            value.CameraAimingPitchSensitivityInputModifier=RequiredProperty(modelType,"CameraAimingPitchSensitivityInputModifier",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);
            Type characterControllerType=value.CharacterController.FieldType;
            value.InputYawScale=RequiredProperty(characterControllerType,"InputYawScale",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);
            value.InputPitchScale=RequiredProperty(characterControllerType,"InputPitchScale",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);
            Type infoType=LoadedType("CSharpScript.Core.Common.Info");
            value.InfoInstance=RequiredProperty(infoType,"Instance",BindingFlags.Static|BindingFlags.Public|BindingFlags.NonPublic);
            value.IsInKeyBoard=RequiredMethod(infoType,"IsInKeyBoard",Type.EmptyTypes);
            Type characterModelType=type.Assembly.GetType("CharacterModel",true);
            value.CharacterModelInstance=RequiredProperty(characterModelType,"Instance",BindingFlags.Static|BindingFlags.Public|BindingFlags.NonPublic);
            value.SelfCenteredTimeDilation=RequiredProperty(characterModelType,"SelfCenteredTimeDilation",BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic);
            value.GetCurrentValue=RequiredMethod(value.SensitivityYawCurve.FieldType,"GetCurrentValue",new Type[]{typeof(float)});
            if(value.SensitivityPitchCurve.FieldType!=value.SensitivityYawCurve.FieldType||value.GetCurrentValue.ReturnType!=typeof(float)||
                value.IsAiming.ReturnType!=typeof(bool)||value.IsInGamepad.ReturnType!=typeof(bool)||value.IsInTouch.ReturnType!=typeof(bool)||
                value.IsInKeyBoard.ReturnType!=typeof(bool)||value.InputYawScale.PropertyType!=typeof(float)||value.InputPitchScale.PropertyType!=typeof(float))
                throw new InvalidOperationException("Configured look contract changed");
            configuredLookBinding=value;return value;
        }
        private static float ConfiguredField(FieldInfo field,object target){return Convert.ToSingle(field.GetValue(target));}
        private static float ConfiguredCurve(ConfiguredLookBinding binding,FieldInfo field,object controls,float x){
            object curve=field.GetValue(controls);if(curve==null)throw new InvalidOperationException("Configured look curve missing");
            return Convert.ToSingle(binding.GetCurrentValue.Invoke(curve,new object[]{x}));
        }
        private static float ConfiguredLerp(float minimum,float maximum,float alpha){return minimum+(maximum-minimum)*alpha;}
        private static void ReportConfiguredLookError(){try{if(observe!=null)observe(36);}catch{}}
        private static void CalculateConfiguredLookDelta(object camera,float dt,float lookX,float lookY,out float yawDelta,out float pitchDelta){
            yawDelta=0;pitchDelta=0;
            if(lookX==0&&lookY==0)return;
            try{
                if(camera==null||!Finite(dt)||dt<0||!Finite(lookX)||!Finite(lookY))throw new InvalidOperationException("Invalid configured look input");
                ConfiguredLookBinding binding=BindConfiguredLook(camera.GetType());
                object controls=binding.CameraInputController.GetValue(camera),characterController=binding.CharacterController.GetValue(camera);
                if(controls==null||characterController==null)throw new InvalidOperationException("Configured look controller missing");
                bool gamepad=(bool)binding.IsInGamepad.Invoke(controls,null);
                bool keyboard=false,touch=(bool)binding.IsInTouch.Invoke(controls,null);
                if(!gamepad){object info=binding.InfoInstance.GetValue(null,null);if(info==null)throw new InvalidOperationException("Input mode unavailable");keyboard=(bool)binding.IsInKeyBoard.Invoke(info,null);}
                float x=lookX,y=lookY,frameScale=Math.Min(dt,0.033333f);
                if(gamepad){float rate=ConfiguredField(binding.GamepadInputRate,controls);x*=rate;y*=rate;}
                else if(keyboard){object model=binding.CharacterModelInstance.GetValue(null,null);if(model==null)throw new InvalidOperationException("Character model unavailable");
                    float dilation=Convert.ToSingle(binding.SelfCenteredTimeDilation.GetValue(model));x*=dilation/60f;y*=dilation/60f;}
                else if(touch){x*=180f*ConfiguredField(binding.MobileDensityYawScale,controls);y*=180f*ConfiguredField(binding.MobileDensityPitchScale,controls);frameScale=0.016666f;}
                object cameraModel=binding.CameraModel.GetValue(controls,null);if(cameraModel==null)throw new InvalidOperationException("Camera model unavailable");
                bool aiming=(bool)binding.IsAiming.Invoke(controls,null);
                float yawModifier=Convert.ToSingle((aiming?binding.CameraAimingYawSensitivityInputModifier:binding.CameraBaseYawSensitivityInputModifier).GetValue(cameraModel,null));
                float pitchModifier=Convert.ToSingle((aiming?binding.CameraAimingPitchSensitivityInputModifier:binding.CameraBasePitchSensitivityInputModifier).GetValue(cameraModel,null));
                x*=yawModifier;y*=pitchModifier;
                if(!Finite(x)||!Finite(y))throw new InvalidOperationException("Configured look scale invalid");
                float magnitude=(float)Math.Sqrt(x*x+y*y);
                float yawRange=ConfiguredField(binding.SensitivityYawRange,controls),pitchRange=ConfiguredField(binding.SensitivityPitchRange,controls);
                if(!Finite(magnitude)||!Finite(yawRange)||!Finite(pitchRange)||yawRange<=0||pitchRange<=0)throw new InvalidOperationException("Configured look range invalid");
                float yawCurve=ConfiguredCurve(binding,binding.SensitivityYawCurve,controls,magnitude/yawRange);
                float pitchCurve=ConfiguredCurve(binding,binding.SensitivityPitchCurve,controls,magnitude/pitchRange);
                float yawSensitivity=ConfiguredLerp(ConfiguredField(binding.SensitivityYawMin,controls),ConfiguredField(binding.SensitivityYawMax,controls),yawCurve);
                float pitchSensitivity=ConfiguredLerp(ConfiguredField(binding.SensitivityPitchMin,controls),ConfiguredField(binding.SensitivityPitchMax,controls),pitchCurve);
                float inputSpeedMax=ConfiguredField(binding.InputSpeedMax,controls);
                float yawInput=Math.Max(-inputSpeedMax,Math.Min(inputSpeedMax,x*yawSensitivity*frameScale));
                float pitchInput=Math.Max(-inputSpeedMax,Math.Min(inputSpeedMax,y*pitchSensitivity*frameScale));
                yawDelta=yawInput*Convert.ToSingle(binding.InputYawScale.GetValue(characterController,null));
                pitchDelta=pitchInput*Convert.ToSingle(binding.InputPitchScale.GetValue(characterController,null));
                if(!Finite(inputSpeedMax)||inputSpeedMax<0||!Finite(yawSensitivity)||!Finite(pitchSensitivity)||!Finite(yawDelta)||!Finite(pitchDelta))
                    throw new InvalidOperationException("Configured look output invalid");
            }catch{yawDelta=pitchDelta=0;ReportConfiguredLookError();}
        }
        public static void SetOriginal(IntPtr trampoline) {
            DynamicMethod method = new DynamicMethod("WuWaOriginalCameraTransform", typeof(void), new Type[] { typeof(object), typeof(float) }, typeof(ManagedViewGuard), true);
            ILGenerator il = method.GetILGenerator();
            il.Emit(OpCodes.Ldarg_0); il.Emit(OpCodes.Ldarg_1); il.Emit(OpCodes.Ldc_I8, trampoline.ToInt64()); il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli, CallingConventions.Standard, typeof(void), new Type[] { typeof(object), typeof(float) }, null);
            il.Emit(OpCodes.Ret);
            original = (Action<object, float>)method.CreateDelegate(typeof(Action<object, float>));
        }
        public static void SetSprintOriginal(IntPtr trampoline) {
            DynamicMethod method = new DynamicMethod("WuWaOriginalSprintPress", typeof(void), new Type[] { typeof(object) }, typeof(ManagedViewGuard), true);
            ILGenerator il = method.GetILGenerator();
            il.Emit(OpCodes.Ldarg_0); il.Emit(OpCodes.Ldc_I8, trampoline.ToInt64()); il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli, CallingConventions.Standard, typeof(void), new Type[] { typeof(object) }, null);
            il.Emit(OpCodes.Ret);
            originalSprint = (Action<object>)method.CreateDelegate(typeof(Action<object>));
        }
        public static void SetCommandOriginal(IntPtr trampoline) {
            DynamicMethod method = new DynamicMethod("WuWaOriginalGetCommand", typeof(object), new Type[] { typeof(object), typeof(float), typeof(object) }, typeof(ManagedViewGuard), true);
            ILGenerator il = method.GetILGenerator();
            il.Emit(OpCodes.Ldarg_0); il.Emit(OpCodes.Ldarg_1); il.Emit(OpCodes.Ldarg_2); il.Emit(OpCodes.Ldc_I8, trampoline.ToInt64()); il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli, CallingConventions.Standard, typeof(object), new Type[] { typeof(object), typeof(float), typeof(object) }, null);
            il.Emit(OpCodes.Ret);
            originalCommand = (Func<object, float, object, object>)method.CreateDelegate(typeof(Func<object, float, object, object>));
        }
        public static void SetInputActionOriginal(IntPtr trampoline) {
            DynamicMethod method = new DynamicMethod("WuWaOriginalInputAction", typeof(bool), new Type[] { typeof(object), typeof(string), typeof(bool) }, typeof(ManagedViewGuard), true);
            ILGenerator il = method.GetILGenerator();
            il.Emit(OpCodes.Ldarg_0); il.Emit(OpCodes.Ldarg_1); il.Emit(OpCodes.Ldarg_2); il.Emit(OpCodes.Ldc_I8, trampoline.ToInt64()); il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli, CallingConventions.Standard, typeof(bool), new Type[] { typeof(object), typeof(string), typeof(bool) }, null);
            il.Emit(OpCodes.Ret);
            originalInputAction = (Func<object, string, bool, bool>)method.CreateDelegate(typeof(Func<object, string, bool, bool>));
        }
        private static void BindQuickAdjust() {
            if (quickAdjustBound || quickAdjustFailed) return;
            quickAdjustBound = true;
            try {
                Assembly game = cameraType.Assembly;
                Type settingsType = game.GetType("CSharpScript.Game.InputSetting.InputSettings", false);
                Type distType = game.GetType("CSharpScript.Game.Ui.InputDistributeController", false);
                if (settingsType == null || distType == null) { quickAdjustFailed = true; return; }
                inputSettingsInstance = settingsType.GetProperty("Instance", BindingFlags.Static | BindingFlags.Public | BindingFlags.FlattenHierarchy);
                isInputKeyDown = settingsType.GetMethod("IsInputKeyDown", new Type[] { typeof(string) });
                inputActionKeyMap = settingsType.GetMethod("GetInputActionKeyMap",new Type[] { typeof(string) });
                inputDistributeInstance = distType.GetProperty("Instance", BindingFlags.Static | BindingFlags.Public | BindingFlags.FlattenHierarchy);
                isAllowZoomInput = distType.GetMethod("IsAllowFightCameraZoomInput", Type.EmptyTypes);
                isAllowMoveInput = distType.GetMethod("IsAllowFightMoveInput", Type.EmptyTypes);
                if (inputSettingsInstance == null || isInputKeyDown == null || inputDistributeInstance == null || isAllowZoomInput == null)
                    quickAdjustFailed = true;
            } catch { quickAdjustFailed = true; }
        }
        private static bool IsGamepadKeyDown(string keyName) {
            if (quickAdjustFailed || inputSettingsInstance == null || isInputKeyDown == null) return false;
            object inst = inputSettingsInstance.GetValue(null, null);
            return inst != null && (bool)isInputKeyDown.Invoke(inst, new object[] { keyName });
        }
        internal sealed class InputChordFilter {
            private static readonly string[] directions={"Gamepad_DPad_Up","Gamepad_DPad_Right","Gamepad_DPad_Down","Gamepad_DPad_Left"};
            private readonly Dictionary<string,bool> quickActions=new Dictionary<string,bool>(StringComparer.Ordinal);
            private readonly Dictionary<string,bool> cycleActions=new Dictionary<string,bool>(StringComparer.Ordinal);
            private IntPtr pawn,owner;
            internal bool HasCaptured { get { return quickActions.Count!=0||cycleActions.Count!=0; } }
            internal void RetainScope(IntPtr currentPawn,IntPtr currentOwner,bool quick,bool cycle) {
                bool same=currentPawn==pawn&&currentOwner==owner;
                if(!same||!quick)quickActions.Clear();
                if(!same||!cycle)cycleActions.Clear();
                pawn=currentPawn;owner=currentOwner;
            }
            internal bool Filter(IntPtr currentPawn,IntPtr currentOwner,string action,bool pressed,bool quick,bool cycle,
                                 Func<string,bool> down,Func<string,string,bool> mapped) {
                RetainScope(currentPawn,currentOwner,quick,cycle);
                if(!pressed)return quickActions.Remove(action)|cycleActions.Remove(action);
                if(quickActions.ContainsKey(action)||cycleActions.ContainsKey(action))return true;
                if((!quick&&!cycle)||!down("Gamepad_LeftShoulder"))return false;
                const string l3="Gamepad_LeftThumbstick";
                if(cycle&&down(l3)&&mapped(action,l3)){cycleActions[action]=true;return true;}
                if(quick)foreach(string direction in directions)
                    if(down(direction)&&mapped(action,direction)){quickActions[action]=true;return true;}
                return false;
            }
        }
        private static bool GameOwnsForeground() {
            uint process;
            return GetWindowThreadProcessId(GetForegroundWindow(),out process)!=0&&process==GetCurrentProcessId();
        }
        private static bool MappedGamepadAction(string action,string key) {
            if(inputActionKeyMap==null)return false;
            object settings=inputSettingsInstance.GetValue(null,null);
            IDictionary mappings=settings==null?null:inputActionKeyMap.Invoke(settings,new object[]{action}) as IDictionary;
            if(mappings==null)return false;
            foreach(object group in mappings.Values){
                IDictionary keys=group as IDictionary;
                if(keys!=null&&keys.Contains(key))return true;
            }
            return false;
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static bool FilterInputAction(object ctrl, string action, bool pressed) {
            bool block = false;
            if (!inputActionReentered && !string.IsNullOrEmpty(action)) {
                // A panel click can reach the game through its action dispatcher even
                // when the OS mouse message was consumed. Pair only presses we own.
                if (!pressed && panelActions.Remove(action)) return true;
                if (pressed && follow != null && follow(IntPtr.Zero, IntPtr.Zero, 0, 0, 43) == 1) {
                    if (!panelActions.Contains(action)) panelActions.Add(action);
                    return true;
                }
                if (pressed) panelActions.Remove(action);
                if(pressed)CinemaNotice(3);
                inputActionReentered = true;
                try {
                    object camera=activeCamera==null?null:activeCamera.Target;
                    if(faulted||camera==null||follow==null||gamepadMode==null||!gamepadMode()||
                       !GameOwnsForeground()){
                        inputChords=null;
                    }else{
                        BindQuickAdjust();
                        object pawn=character.GetValue(camera),owner=controller.GetValue(camera);
                        if(quickAdjustFailed||pawn==null||owner==null||!AllowGamepadCameraInput())inputChords=null;
                        else if(inputChords!=null||IsGamepadKeyDown("Gamepad_LeftShoulder")){
                            if(inputChords==null)inputChords=new InputChordFilter();
                            IntPtr pawnId=(IntPtr)pawnPointer.GetValue(pawn),ownerId=(IntPtr)controllerPointer.GetValue(owner);
                            bool quick=follow(pawnId,ownerId,-1,.016f,39)==1,cycle=follow(pawnId,ownerId,-1,.016f,40)==1;
                            block=inputChords.Filter(pawnId,ownerId,action,pressed,quick,cycle,IsGamepadKeyDown,MappedGamepadAction);
                            if(!inputChords.HasCaptured)inputChords=null;
                        }
                    }
                } catch { inputChords=null; }
                finally { inputActionReentered = false; }
            }
            if (block) return true;
            return originalInputAction != null && originalInputAction(ctrl, action, pressed);
        }
        private static bool AllowGamepadCameraInput() {
            object dist=inputDistributeInstance==null?null:inputDistributeInstance.GetValue(null,null);
            return dist==null||isAllowZoomInput==null||(bool)isAllowZoomInput.Invoke(dist,null);
        }
        private static void SampleQuickAdjust(object camera, IntPtr pawn, IntPtr owner, float dt) {
            if (follow == null || !Finite(dt) || dt <= 0 || dt > 0.25f) return;
            try {
                if (follow(pawn, owner, -1, dt, 39) != 1) return;
                BindQuickAdjust();
                bool isGamepad = gamepadMode != null && gamepadMode();
                if (isGamepad) {
                    if (!quickAdjustFailed && !AllowGamepadCameraInput()) return;
                    bool l1 = IsGamepadKeyDown("Gamepad_LeftShoulder");
                    int ri = 0, ui = 0;
                    if (l1) {
                        if (IsGamepadKeyDown("Gamepad_DPad_Right")) ri += 1;
                        if (IsGamepadKeyDown("Gamepad_DPad_Left")) ri -= 1;
                        if (IsGamepadKeyDown("Gamepad_DPad_Up")) ui += 1;
                        if (IsGamepadKeyDown("Gamepad_DPad_Down")) ui -= 1;
                    }
                    follow(pawn, owner, (ri + 1) * 3 + (ui + 1), dt, 39);
                } else {
                    // In KB/M mode, holding Alt unlocks the cursor and disables game fight-input gates;
                    // C++ scope_ already guarantees we are in live over-shoulder world with F11 closed.
                    follow(pawn, owner, 9, dt, 39);
                }
            } catch { inputChords=null; }
        }
        private static void SampleGamepadCycle(object camera, IntPtr pawn, IntPtr owner, float dt) {
            if (follow == null || !Finite(dt) || dt <= 0 || dt > 0.25f) { gamepadCycleL3WasDown = false; return; }
            try {
                if (follow(pawn, owner, -1, dt, 40) != 1) { gamepadCycleL3WasDown = false; return; }
                BindQuickAdjust();
                if (gamepadMode == null || !gamepadMode() || quickAdjustFailed || !AllowGamepadCameraInput()) { gamepadCycleL3WasDown = false; return; }
                bool l1 = IsGamepadKeyDown("Gamepad_LeftShoulder");
                bool l3 = IsGamepadKeyDown("Gamepad_LeftThumbstick");
                if (l1 && l3 && !gamepadCycleL3WasDown) {
                    follow(pawn, owner, 1, dt, 40);
                }
                gamepadCycleL3WasDown = l3;
            } catch { inputChords=null; gamepadCycleL3WasDown = false; }
        }
        private static bool OwnedBackwardInput(object input) {
            object camera = activeCamera == null ? null : activeCamera.Target;
            if (camera == null || camera.GetType() != cameraType || !ReferenceEquals(cameraInput.GetValue(camera), input) ||
                CapabilityCompatibility.LocalInput(Read(input,CapabilityCompatibility.InputSpaceField)) || (bool)Read(input, "InCameraFollowInput") || !Backward(input)) return false;
            object pawn = character.GetValue(camera), owner = controller.GetValue(camera);
            return pawn != null && owner != null && follow((IntPtr)pawnPointer.GetValue(pawn), (IntPtr)controllerPointer.GetValue(owner), 0, 0.016f, 2) == 1;
        }
        private static bool AcknowledgeSprintInput(object input) {
            object camera = activeCamera == null ? null : activeCamera.Target;
            if (camera == null || !ReferenceEquals(cameraInput.GetValue(camera), input)) return false;
            object pawn = character.GetValue(camera), owner = controller.GetValue(camera);
            return pawn != null && owner != null && follow((IntPtr)pawnPointer.GetValue(pawn), (IntPtr)controllerPointer.GetValue(owner), 0, .016f, 37) == 1;
        }
        private static void EndReverseSprint() {
            object move = reverseMove, state = reverseState; float ownedSpeed = reverseSpeed;
            reverseRequested = false; reverseInput = reverseMove = reverseState = null; reversePawn = IntPtr.Zero; reverseSpeed = 0;
            if (move == null) return;
            // Restore our override using the current gait; the optional Nullable argument must be explicit.
            if (Math.Abs(Convert.ToSingle(Read(move,"OverrideMaxSpeed")) - ownedSpeed) < .01f) {
                Call(move,"ResetOverrideMaxSpeed");
                move.GetType().GetMethod("ResetMaxSpeed").Invoke(move,new object[] { Call(state,"get_MoveState") });
            }
            observe(33);
        }
        private static void RequestReverseSprint(object input) {
            if (!AcknowledgeSprintInput(input)) return;
            if (reverseInput != null && !ReferenceEquals(reverseInput,input)) EndReverseSprint();
            reverseInput = input; reverseRequested = true;
        }
        private static void MaintainReverseSprint(object camera) {
            if (!reverseRequested) return;
            object input = cameraInput.GetValue(camera), pawn = character.GetValue(camera);
            if (!ReferenceEquals(input,reverseInput) || pawn == null || !OwnedBackwardInput(input)) { EndReverseSprint(); return; }
            IntPtr pawnId = (IntPtr)pawnPointer.GetValue(pawn);
            if (reverseMove != null && pawnId != reversePawn) { EndReverseSprint(); return; }
            object move = Read(input,"MoveComp"), state = Read(input,"StateComp"), skill = Read(input,"SkillComponent");
            if (move == null || state == null || skill == null || Convert.ToInt32(Call(state,"get_PositionState")) != 0 ||
                (bool)Call(input,"IsActorRelativeMove") || (bool)Call(move,"get_LockedRotation") || Call(skill,"get_CurrentSkill") != null ||
                Convert.ToInt32(Read(move,"SpeedLockFrame")) > 0) { EndReverseSprint(); return; }
            object gait = Read(state,"RoleGaitComponent");
            if (gait == null) { EndReverseSprint(); return; }
            MethodInfo permitted = gait.GetType().GetMethod("EnableRoleGaitState");
            object sprint = Enum.ToObject(permitted.GetParameters()[0].ParameterType,3);
            if (!(bool)permitted.Invoke(gait,new object[] { sprint })) { EndReverseSprint(); return; }
            float currentSpeed = Convert.ToSingle(Read(move,"OverrideMaxSpeed"));
            float speed = Convert.ToSingle(Call(move,"get_SprintSpeed")), run = Convert.ToSingle(Call(move,"get_RunSpeed"));
            if (!Finite(speed) || speed <= 0 || speed <= run || (reverseMove == null && currentSpeed > 0) ||
                (reverseMove != null && (!ReferenceEquals(reverseMove,move) || Math.Abs(currentSpeed-reverseSpeed) >= .01f))) { EndReverseSprint(); return; }
            if (reverseMove == null || Math.Abs(speed-reverseSpeed) >= .01f) {
                move.GetType().GetMethod("SetOverrideMaxSpeed",new Type[] { typeof(float) }).Invoke(move,new object[] { speed });
                bool entering = reverseMove == null; reverseMove = move; reverseState = state; reverseSpeed = speed; reversePawn = pawnId;
                if (entering) observe(32);
            }
            object owner = controller.GetValue(camera);
            follow(pawnId,(IntPtr)controllerPointer.GetValue(owner),speed,Convert.ToSingle(Read(move,"Speed")),38);
            observe(35);
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static object Command(object input, float dt, object evt) {
            bool block = false;
            if (!commandReentered && !faulted && input != null && evt != null) {
                commandReentered = true;
                try {
                    string action = Member(evt, "Action").ToString(), state = Member(evt, "State").ToString();
                    // The dodge key can start a turning skill before the separate sprint-retain command.
                    if (action == "\u95ea\u907f") {
                        if ((state == "Press" || state == "Hold") && OwnedBackwardInput(input)) { block = true; RequestReverseSprint(input); }
                        else if (state == "Release" && ReferenceEquals(reverseInput,input)) { AcknowledgeSprintInput(input); EndReverseSprint(); block = true; }
                    }
                    if (block) {
                        // Match the game's discarded-hold convention so CacheInputs cannot replay this press later.
                        PropertyInfo property = evt.GetType().GetProperty("Action");
                        // EInputAction is a value type with a static None field, not a CLR enum.
                        if (property != null) property.SetValue(evt, property.PropertyType.GetField("None", BindingFlags.Public | BindingFlags.Static).GetValue(null), null);
                        else { FieldInfo field = Field(evt.GetType(), "Action"); field.SetValue(evt, field.FieldType.GetField("None", BindingFlags.Public | BindingFlags.Static).GetValue(null)); }
                    }
                    observe(block ? 9 : 10);
                } catch { block = false; try { observe(11); } catch { } }
                finally { commandReentered = false; }
            }
            return block ? null : originalCommand(input, dt, evt);
        }
        private static bool Backward(object input) {
            object axes = Call(input, "GetMoveVectorCache");
            double x = Convert.ToDouble(Member(axes, "X")), y = Convert.ToDouble(Member(axes, "Y"));
            return !double.IsNaN(x) && !double.IsNaN(y) && Math.Abs(x) <= 1.001 && Math.Abs(y) <= 1.001 && x < -0.001;
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static void Sprint(object state) {
            bool block = false;
            if (!sprintReentered && !faulted && state != null && state.GetType() == sprintType) {
                sprintReentered = true;
                try {
                    object camera = activeCamera == null ? null : activeCamera.Target;
                    if (camera != null && camera.GetType() == cameraType) {
                        object input = cameraInput.GetValue(camera);
                        object pawn = character.GetValue(camera), owner = controller.GetValue(camera);
                        if (input != null && pawn != null && owner != null && ReferenceEquals(Read(input, "StateComp"), state) &&
                            !CapabilityCompatibility.LocalInput(Read(input,CapabilityCompatibility.InputSpaceField)) && !(bool)Read(input, "InCameraFollowInput") && Backward(input)) {
                            block = follow((IntPtr)pawnPointer.GetValue(pawn), (IntPtr)controllerPointer.GetValue(owner), 0, 0.016f, 2) == 1;
                            if (block) RequestReverseSprint(input);
                        }
                    }
                    observe(block ? 5 : 6);
                } catch { try { observe(7); } catch { } }
                finally { sprintReentered = false; }
            }
            if (!block) originalSprint(state);
        }
        private static bool Finite(float value) { return !float.IsNaN(value) && !float.IsInfinity(value) && Math.Abs(value) <= 1000000; }
        private static void Set(object rotation, float p, float y, float r) { pitch.SetValue(rotation, p); yaw.SetValue(rotation, y); roll.SetValue(rotation, r); }
        private static object Read(object value, string name) { return Field(value.GetType(), name).GetValue(value); }
        private static object Member(object value, string name) {
            PropertyInfo property = value.GetType().GetProperty(name, BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance);
            return property != null ? property.GetValue(value, null) : Read(value, name);
        }
        private static void ReleaseAnimationRate() {
            object animation = rateAnimation,mesh = rateMesh;
            bool owned = rateOwned;
            rateAnimation = rateMesh = null; rateOptimization = null; rateOwned = poseReady = false;
            if (owned && animation != null && mesh != null && (bool)Call(mesh,"IsValid") && (bool)Member(animation,"Valid")) {
                // Recompute from the game's current combat/optimization owners, not an old saved flag.
                Call(animation,"RefreshAnimOptimization"); observe(24);
            }
            observe(30);
        }
        private static void MaintainAnimationRate(object camera, IntPtr pawn, IntPtr owner) {
            if (animationType == null || form == null || rateFaulted) return;
            try {
                object input = cameraInput.GetValue(camera);
                if (input == null) { ReleaseAnimationRate(); return; }
                object entity = Member(input,"Entity"),animation = null;
                if(animationEntityType!=entity.GetType()) {
                    animationEntityType=entity.GetType();animationGetter=null;
                    foreach (MethodInfo method in animationEntityType.GetMethods()) {
                        if (method.Name == "GetComponent" && method.IsGenericMethodDefinition && method.GetGenericArguments().Length == 1 && method.GetParameters().Length == 0) {
                            animationGetter=method.MakeGenericMethod(animationType);break;
                        }
                    }
                }
                if(animationGetter!=null)animation=animationGetter.Invoke(entity,null);
                object mesh = animation != null && (bool)Member(animation,"Valid") ? Read(animation,"Mesh") : null;
                if (mesh == null || !(bool)Call(mesh,"IsValid") || form(pawn,owner,(IntPtr)Read(mesh,"_NativePtr"),18) != 1) {
                    ReleaseAnimationRate(); return;
                }
                bool changed = !ReferenceEquals(animation,rateAnimation) || !ReferenceEquals(mesh,rateMesh);
                if (changed) {
                    ReleaseAnimationRate(); rateAnimation=animation; rateMesh=mesh;
                    rateOptimization=mesh.GetType().GetProperty("bEnableUpdateRateOptimizations");
                    if (rateOptimization == null || rateOptimization.PropertyType != typeof(bool) || !rateOptimization.CanWrite)
                        throw new InvalidOperationException("Animation optimization property contract changed");
                }
                if ((bool)rateOptimization.GetValue(mesh,null)) {
                    rateOptimization.SetValue(mesh,false,null); rateOwned=true;
                    if ((bool)rateOptimization.GetValue(mesh,null)) throw new InvalidOperationException("Animation optimization write did not apply");
                    observe(23);
                } else if (changed) observe(27);
                ulong frame = Convert.ToUInt64(Member(mesh,"LastPoseTickFrame"));
                observe(poseReady && frame==poseFrame ? 26 : 25); poseFrame=frame; poseReady=true; observe(29);
            } catch {
                rateFaulted=true;observe(28);
                try { ReleaseAnimationRate(); } catch { observe(28); }
            }
        }
        private static object ClassArgument(object value, Type target) {
            if (target.IsInstanceOfType(value)) return value;
            foreach (MethodInfo method in target.GetMethods(BindingFlags.Static | BindingFlags.Public))
                if (method.Name == "op_Implicit" && method.ReturnType == target && method.GetParameters().Length == 1 && method.GetParameters()[0].ParameterType.IsInstanceOfType(value)) return method.Invoke(null, new object[] { value });
            ConstructorInfo constructor = target.GetConstructor(new Type[] { typeof(IntPtr) });
            if (constructor != null) return constructor.Invoke(new object[] { (IntPtr)Read(value, "_NativePtr") });
            throw new InvalidOperationException("Skeletal class argument contract changed");
        }
        private static void ObserveForm(object characterObject, IntPtr pawn, IntPtr owner) {
            if (form == null) return;
            if (form(pawn, owner, IntPtr.Zero, -1) != 1) { foxPawn = IntPtr.Zero; foxComponent = null; form(pawn, owner, IntPtr.Zero, 0); return; }
            if (foxPawn != pawn) { foxPawn = pawn; foxComponent = null; }
            if (foxComponent == null) {
                object klass = skeletalType.GetMethod("StaticClass", BindingFlags.Static | BindingFlags.Public | BindingFlags.DeclaredOnly).Invoke(null, null);
                MethodInfo enumerate = characterObject.GetType().GetMethod("K2_GetComponentsByClass");
                object components = enumerate.Invoke(characterObject, new object[] { ClassArgument(klass, enumerate.GetParameters()[0].ParameterType) });
                int count = Convert.ToInt32(Call(components, "Num")); if (count < 0 || count > 64) throw new InvalidOperationException("Component enumeration bound changed");
                MethodInfo get = components.GetType().GetMethod("Get", new Type[] { typeof(int) });
                for (int i = 0; i < count; i++) {
                    object component = get.Invoke(components, new object[] { i }); if (component == null) continue;
                    IntPtr pointer = (IntPtr)Read(component, "_NativePtr");
                    if (form(pawn, owner, pointer, -1) == 3) { if (foxComponent != null) throw new InvalidOperationException("Ambiguous fox component"); foxComponent = component; }
                }
            }
            if (foxComponent == null) { form(pawn, owner, IntPtr.Zero, 0); return; }
            IntPtr mesh = (IntPtr)Read(foxComponent, "_NativePtr");
            bool visible = (bool)Call(foxComponent, "IsVisible") && !(bool)Member(foxComponent, "bHiddenInGame");
            form(pawn, owner, mesh, visible ? 1 : 0);
        }
        private static object Call(object value, string name) {
            for (Type type = value.GetType(); type != null; type = type.BaseType) {
                MethodInfo method = type.GetMethod(name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly, null, Type.EmptyTypes, null);
                if (method != null) return method.Invoke(value, null);
            }
            throw new MissingMethodException(name);
        }
        private static bool TryReadOptionalBool(object target, string name) {
            if (target == null) return false;
            try {
                Type t = target.GetType();
                PropertyInfo p = t.GetProperty(name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic);
                if (p != null && p.PropertyType == typeof(bool)) return (bool)p.GetValue(target, null);
                for (Type c = t; c != null; c = c.BaseType) {
                    FieldInfo f = c.GetField(name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly);
                    if (f != null && f.FieldType == typeof(bool)) return (bool)f.GetValue(target);
                }
            } catch { }
            return false;
        }
        private static float TryReadOptionalFloat(object target, string name) {
            if (target == null) return 0f;
            try {
                Type t = target.GetType();
                PropertyInfo p = t.GetProperty(name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic);
                if (p != null) return Convert.ToSingle(p.GetValue(target, null));
                for (Type c = t; c != null; c = c.BaseType) {
                    FieldInfo f = c.GetField(name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly);
                    if (f != null) return Convert.ToSingle(f.GetValue(target));
                }
            } catch { }
            return 0f;
        }
        private static object TryReadOptionalMember(object target, string name) {
            if (target == null) return null;
            try {
                Type t = target.GetType();
                PropertyInfo p = t.GetProperty(name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic);
                if (p != null) return p.GetValue(target, null);
                for (Type c = t; c != null; c = c.BaseType) {
                    FieldInfo f = c.GetField(name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly);
                    if (f != null) return f.GetValue(target);
                }
            } catch { }
            return null;
        }
        private static bool HasActiveMontage(object animation) {
            if (animation == null) return false;
            try {
                object shell = TryReadOptionalMember(animation, "ShellAnimInstance");
                if (shell != null) {
                    MethodInfo m = shell.GetType().GetMethod("GetCurrentActiveMontage", BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic, null, Type.EmptyTypes, null);
                    if (m != null && m.Invoke(shell, null) != null) return true;
                }
                object main = TryReadOptionalMember(animation, "MainAnimInstance");
                if (main != null) {
                    MethodInfo m = main.GetType().GetMethod("GetCurrentActiveMontage", BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic, null, Type.EmptyTypes, null);
                    if (m != null && m.Invoke(main, null) != null) return true;
                }
            } catch { }
            return false;
        }
        private static void FollowBody(object camera, IntPtr pawn, IntPtr owner, float requestedYaw, float dt) {
            if (follow == null) return;
            object input = cameraInput.GetValue(camera); if (input == null) return;
            object movement = Read(input, "MoveComp"), actor = Read(input, "ActorComp"), state = Read(input, "StateComp"), skill = Read(input, "SkillComponent");
            if (movement == null || actor == null || state == null || skill == null) return;
            long now = DateTime.UtcNow.Ticks;
            if (followLastPawn != pawn) {
                followLastPawn = pawn;
                holdMoveFacing = false;
                followSprintGraceUntil = 0;
                followTransitionGraceUntil = now + TimeSpan.TicksPerMillisecond * 200;
                followResumeRampUntil = 0;
                followWasBlocked = true;
            }
            if (CapabilityCompatibility.LocalInput(Read(input,CapabilityCompatibility.InputSpaceField)) || (bool)Read(input, "InCameraFollowInput")) { followWasBlocked = true; observe(101); return; }
            if (Backward(input) && Convert.ToInt32(Call(state, "get_MoveState")) == 6 && follow(pawn, owner, requestedYaw, dt, 2) == 1) {
                Call(state, "SprintRelease"); observe(8);
            }
            int posState = Convert.ToInt32(Call(state, "get_PositionState"));
            if (posState != 0) {
                followTransitionGraceUntil = now + TimeSpan.TicksPerMillisecond * 260;
                followWasBlocked = true;
            }
            int moveState = Convert.ToInt32(Call(state, "get_MoveState"));
            object axes = Call(input, "GetMoveVectorCache");
            PropertyInfo x = axes.GetType().GetProperty("X"), y = axes.GetType().GetProperty("Y");
            double forward = Convert.ToDouble(x != null ? x.GetValue(axes, null) : Read(axes, "X"));
            double right = Convert.ToDouble(y != null ? y.GetValue(axes, null) : Read(axes, "Y"));
            if (double.IsNaN(forward) || double.IsNaN(right) || Math.Abs(forward) > 1.001 || Math.Abs(right) > 1.001) return;
            bool hasMoveInput = Math.Abs(forward) > 0.0001 || Math.Abs(right) > 0.0001;
            if (moveState == 6 || moveState == 7) followSprintGraceUntil = now + TimeSpan.TicksPerMillisecond * 400;
            else if (hasMoveInput) followSprintGraceUntil = 0;
            bool inSprintGrace = !hasMoveInput && moveState != 6 && moveState != 7 && now < followSprintGraceUntil;
            int gate = BodyTurnGate(input, movement, state, skill);
            if (gate != 0) { followWasBlocked = true; observe(100 + gate); return; }
            if (now < followTransitionGraceUntil || inSprintGrace || BodyAnimationOwnsRotation(actor, movement, state)) {
                followWasBlocked = true;
                return;
            }
            if (CapabilityCompatibility.InputSpaceField == "InputDirectSpaceInternal") {
                if (explicitYawInput) holdMoveFacing = false;
                else if (hasMoveInput) holdMoveFacing = true;
                if (holdMoveFacing) return;
            }
            int word = follow(pawn, owner, requestedYaw, dt, 0); if ((word & 65536) == 0) return;
            if (followWasBlocked) {
                followWasBlocked = false;
                followResumeRampUntil = now + TimeSpan.TicksPerMillisecond * 300;
            }
            float target = (word & 65535) * 0.01f - 180.0f;
            actor.GetType().GetMethod("SetInputRotatorByNumber", new Type[] { typeof(float), typeof(float), typeof(float) }).Invoke(actor, new object[] { 0.0f, target, 0.0f });
            float turnRate = !hasMoveInput ? 3600.0f : (now < followResumeRampUntil ? 420.0f : 780.0f);
            RotateThroughMovement(movement, Read(actor, "InputRotatorInternal"), dt, turnRate);
            if (follow(pawn, owner, requestedYaw, dt, 1) == 1) observe(2); else observe(4);
        }

        private static int BodyTurnGate(object input, object movement, object state, object skill) {
            int gate = ((bool)Call(input, "IsActorRelativeMove") ? 2 : 0) | ((bool)Call(movement, "get_LockedRotation") ? 4 : 0) |
                (Call(skill, "get_CurrentSkill") != null ? 8 : 0) | (Convert.ToInt32(Call(state, "get_PositionState")) != 0 ? 16 : 0);
            int direction = Convert.ToInt32(Call(state, "get_DirectionState")); if (direction == 0 || direction == 1) gate |= 32;
            return gate;
        }

        private static bool BodyAnimationOwnsRotation(object actor, object movement, object state) {
            int move = Convert.ToInt32(Call(state, "get_MoveState"));
            object animation = Read(movement, "AnimComp");
            if (move == 3 || move == 5 || move == 7 || Convert.ToSingle(Member(animation, "BattleIdleEndTime")) > 0 ||
                (bool)Call(animation, "HasModelBuffer")) return true;
            if (TryReadOptionalBool(movement, "IsSpecialMove")) return true;
            if (Math.Abs(TryReadOptionalFloat(actor, "OverrideTurnSpeed")) > 0.001f) return true;
            if (HasActiveMontage(animation)) return true;
            return false;
        }
        private static void RotateThroughMovement(object movement, object rotation, float dt, float rate) {
            MethodInfo method = null;
            foreach (MethodInfo candidate in movement.GetType().GetMethods())
                if (candidate.Name == "SmoothCharacterRotation" && candidate.GetParameters().Length == 6) { method = candidate; break; }
            method.Invoke(movement, new object[] { rotation, rate, dt, false, "WuWaCamera.ViewFollow", false });
        }

        private static void FollowGravityBody(object camera, IntPtr pawn, IntPtr owner, float lookPitch, float lookYaw, float dt) {
            if (follow == null || !Finite(dt) || dt<=0 || dt>0.25f || !Finite(lookPitch) || !Finite(lookYaw)) return;
            object input=cameraInput.GetValue(camera);if(input==null || CapabilityCompatibility.LocalInput(Read(input,CapabilityCompatibility.InputSpaceField)) || (bool)Read(input,"InCameraFollowInput"))return;
            object look=lookInput.Invoke(input,null);float turn=(float)ManagedViewGuard.lookYaw.GetValue(look),pitchInput=(float)ManagedViewGuard.lookPitch.GetValue(look);
            if(!Finite(turn)||!Finite(pitchInput)||(turn==0&&pitchInput==0))return;
            object actor=Read(input,"ActorComp"), move=Read(input,"MoveComp"), state=Read(input,"StateComp"), skill=Read(input,"SkillComponent");
            if(actor==null||move==null||state==null||skill==null||Convert.ToInt32(Call(state,"get_PositionState"))!=0||
                (bool)Call(input,"IsActorRelativeMove")||(bool)Call(move,"get_LockedRotation")||Call(skill,"get_CurrentSkill")!=null)return;
            int direction=Convert.ToInt32(Call(state,"get_DirectionState"));if(direction==0||direction==1)return;
            if(BodyAnimationOwnsRotation(actor,move,state))return;
            object up=Member(actor,"ActorUpProxy");double ux=Convert.ToDouble(Member(up,"X")),uy=Convert.ToDouble(Member(up,"Y")),uz=Convert.ToDouble(Member(up,"Z"));
            double size=ux*ux+uy*uy+uz*uz;if(double.IsNaN(size)||size<0.98||size>1.02)return;
            const double radians=Math.PI/180;
            double p=lookPitch*radians,y=lookYaw*radians;
            double fx=Math.Cos(p)*Math.Cos(y),fy=Math.Cos(p)*Math.Sin(y),fz=Math.Sin(p),dot=fx*ux+fy*uy+fz*uz;
            fx-=dot*ux;fy-=dot*uy;fz-=dot*uz;size=Math.Sqrt(fx*fx+fy*fy+fz*fz);if(size<0.001)return;
            fx/=size;fy/=size;fz/=size;double horizontal=Math.Sqrt(fx*fx+fy*fy);if(horizontal<0.001)return;
            double targetP=Math.Atan2(fz,horizontal),targetY=Math.Atan2(fy,fx);
            double rightDot=-Math.Sin(targetY)*ux+Math.Cos(targetY)*uy;
            double upDot=-Math.Sin(targetP)*Math.Cos(targetY)*ux-Math.Sin(targetP)*Math.Sin(targetY)*uy+Math.Cos(targetP)*uz;
            float targetPitch=(float)(targetP/radians),targetYaw=(float)(targetY/radians),targetRoll=(float)(Math.Atan2(rightDot,upDot)/radians);
            if(follow(pawn,owner,targetYaw,dt,4)!=1)return;
            actor.GetType().GetMethod("SetInputRotatorByNumber",new Type[]{typeof(float),typeof(float),typeof(float)}).Invoke(actor,new object[]{targetPitch,targetYaw,targetRoll});
            RotateThroughMovement(move,Read(actor,"InputRotatorInternal"),dt,780.0f);
            observe(follow(pawn,owner,targetYaw,dt,5)==1?13:14);
        }
        private static void ResetHeldView() {
            holdMoveFacing = false;
            if (heldReady) observe(22);
            heldReady = false; heldCamera = null; heldPawn = heldOwner = IntPtr.Zero; heldEpoch = 0;
        }
        private static void SampleZoom(object camera, IntPtr pawn, IntPtr owner, float dt) {
            if(!zoomReady || follow == null || gamepadMode == null || !Finite(dt) || dt<=0 || dt>0.25f)return;
            try{SampleZoomCore(camera,pawn,owner,dt);}
            catch(Exception error){zoomReady=false;CapabilityCompatibility.Failed("ZOOM",error);observe(38);}
        }
        private static void SampleZoomCore(object camera, IntPtr pawn, IntPtr owner, float dt) {
            object input = cameraInput.GetValue(camera), controls = zoomController.GetValue(camera), handle = Member(camera,"CharacterEntityHandle");
            if(input == null || controls == null || handle == null || !(bool)Member(handle,"IsInit") || !(bool)Member(Read(controls,"InputEnable"),"Active") ||
               Convert.ToInt32(Member(Read(controls,"ArmLengthBlockSet"),"Count")) != 0 || (bool)Member(camera,"IsModifiedZoomModifier"))return;
            float axis = Convert.ToSingle(Call(input,"GetZoomInput"));
            float speed = Convert.ToSingle(Read(controls, gamepadMode() ? "GamePadZoomSpeed" : "ZoomSpeed"));
            if(!Finite(axis) || !Finite(speed) || speed<0 || speed>100000)return;
            follow(pawn,owner,-axis*speed*dt,dt,32);
        }
        private static void SampleDynamicFov(object camera, IntPtr pawn, IntPtr owner, float dt) {
            if (follow == null || !Finite(dt) || dt <= 0 || dt > 0.25f || follow(pawn,owner,-1,dt,36) != 1) return;
            object input = cameraInput.GetValue(camera), state = input == null ? null : Read(input,"StateComp");
            if (state == null) { follow(pawn,owner,0,dt,36); return; }
            // Current PE: ECharPositionState.Ground=0, ECharMoveState.Sprint=6; both getters take zero parameters.
            bool ground = Convert.ToInt32(Call(state,"get_PositionState")) == 0;
            bool sprint = Convert.ToInt32(Call(state,"get_MoveState")) == 6;
            follow(pawn,owner,1 | (ground ? 2 : 0) | (sprint ? 4 : 0),dt,36);
        }
        private static bool NormalGravity(object camera) {
            object up = cameraGravityUp.GetValue(camera);
            if (up == null) return false;
            double x = Convert.ToDouble(Member(up,"X")), y = Convert.ToDouble(Member(up,"Y")), z = Convert.ToDouble(Member(up,"Z"));
            object input = cameraInput.GetValue(camera), move = input == null ? null : Read(input,"MoveComp");
            return Math.Abs(x)<0.001 && Math.Abs(y)<0.001 && Math.Abs(z-1)<0.001 &&
                (move == null || (bool)Member(move,"IsStandardGravity"));
        }
        private static bool StablePlayerView(object input) {
            if (input == null || CapabilityCompatibility.LocalInput(Read(input,CapabilityCompatibility.InputSpaceField)) || (bool)Read(input, "InCameraFollowInput")) return false;
            object state = Read(input, "StateComp");
            if (state == null) return false;
            int position=Convert.ToInt32(Call(state,"get_PositionState"));
            if(position!=0 && position!=2 && position!=7)return false; // Ground, Air, Floating
            // Powered flight has its own steering and camera director.
            if(position==2 && Convert.ToInt32(Call(state,"get_MoveState"))==28)return false;
            // Animation owns body rotation during a skill; that does not give it ownership of player look.
            int direction = Convert.ToInt32(Call(state, "get_DirectionState")); return direction != 0 && direction != 1;
        }
        private static void ObserveLocomotion(object camera, IntPtr pawn, IntPtr owner, float requestedYaw, float dt) {
            if (follow == null) return;
            object input = cameraInput.GetValue(camera);
            if(input==null||CapabilityCompatibility.LocalInput(Read(input,CapabilityCompatibility.InputSpaceField))||(bool)Read(input,"InCameraFollowInput")) {
                follow(pawn,owner,requestedYaw,dt,7);return;
            }
            object state=Read(input,"StateComp");
            if(state==null||Convert.ToInt32(Call(state,"get_PositionState"))!=0){follow(pawn,owner,requestedYaw,dt,7);return;}
            if(idlePerformanceInput==null||!ReferenceEquals(idlePerformanceInput.Target,input)){
                idlePerformanceInput=new WeakReference(input);idlePerformanceHeld=false;
            }
            object axes = Call(input, "GetMoveVectorCache");
            double forward = Convert.ToDouble(Member(axes, "X")), right = Convert.ToDouble(Member(axes, "Y"));
            if (double.IsNaN(forward) || double.IsNaN(right) || Math.Abs(forward) > 1.001 || Math.Abs(right) > 1.001) return;
            int stage=7;
            if(Math.Abs(forward)<=0.0001&&Math.Abs(right)<=0.0001){
                object movement=Read(input,"MoveComp"),actor=Read(input,"ActorComp"),skill=Read(input,"SkillComponent");
                bool ordinary=movement!=null&&OrdinaryStandingIdle(movement,state);
                stage=!idlePerformanceHeld&&ordinary&&skill!=null&&BodyTurnGate(input,movement,state,skill)==0&&
                    !BodyAnimationOwnsRotation(actor,movement,state)?6:9;
            }
            else idlePerformanceHeld=false;
            follow(pawn,owner,requestedYaw,dt,stage);
        }
        private static bool OrdinaryStandingIdle(object movement,object state) {
            if(Convert.ToInt32(Call(state,"get_MoveState"))!=1)return false;
            object animation=Read(movement,"AnimComp"),role=animation==null?null:Read(animation,"MainAnimInstanceRole");
            if(role==null)return false;
            if((bool)Member(role,"bPerformance"))idlePerformanceHeld=true;
            return (bool)Member(role,"bStateStand")&&!(bool)Member(role,"bStateSkill")&&!idlePerformanceHeld;
        }
        private static bool HoldView(object camera, IntPtr pawn, IntPtr owner, float dt, ref float p, ref float y, ref float r) {
            explicitYawInput = false;
            object input = cameraInput.GetValue(camera);
            if (follow == null || dt <= 0 || dt > 0.25f || !StablePlayerView(input)) { ResetHeldView(); return false; }
            int epoch = follow(pawn, owner, y, dt, 3);
            if (epoch <= 0) { ResetHeldView(); return false; }
            object axes = lookInput.Invoke(input, null);
            float turn = (float)lookYaw.GetValue(axes), look = (float)lookPitch.GetValue(axes);
            if (!Finite(turn) || !Finite(look)) { ResetHeldView(); return false; }
            explicitYawInput = Math.Abs(turn) > 0.0001f;
            bool same = heldReady && heldEpoch == epoch && heldPawn == pawn && heldOwner == owner && heldCamera != null && ReferenceEquals(heldCamera.Target, camera);
            // The game has already applied sensitivity and inversion to the desired angles.
            // Accept each axis only while that engine input axis is active, not an idle auto turn.
            if (same) { if (turn == 0) y = heldYaw; if (look == 0) p = heldPitch; }
            r = 0;
            if (!same) heldCamera = new WeakReference(camera);
            heldPawn = pawn; heldOwner = owner; heldEpoch = epoch;
            observe(same && turn == 0 && look == 0 ? 20 : 21);
            return true;
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        public static void Transform(object camera, float dt) {
            if (!reentered && !faulted && camera != null && camera.GetType() == cameraType) {
                reentered = true;
                try {
                    if (activeCamera == null || !ReferenceEquals(activeCamera.Target, camera)) activeCamera = new WeakReference(camera);
                    try { MaintainReverseSprint(camera); }
                    catch { try { EndReverseSprint(); } catch { } observe(34); }
                    object pawn = character.GetValue(camera), owner = controller.GetValue(camera);
                    if (setPanelLook != null && follow != null)
                        UpdatePanelLook(pawn != null && follow(IntPtr.Zero, IntPtr.Zero, 0, dt, 41) == 1 && GameOwnsForeground() ? owner : null);
                    object currentCamera = current.GetValue(camera), desiredCamera = desired.GetValue(camera);
                    if(inputChords!=null&&(pawn==null||owner==null||currentCamera==null||desiredCamera==null||
                       gamepadMode==null||!gamepadMode()||!GameOwnsForeground()||!AllowGamepadCameraInput()))inputChords=null;
                    if (pawn != null && owner != null && currentCamera != null && desiredCamera != null) {
                        object a = arm.GetValue(currentCamera), b = arm.GetValue(desiredCamera);
                        if (a != null && b != null) {
                            IntPtr pawnId = (IntPtr)pawnPointer.GetValue(pawn), ownerId = (IntPtr)controllerPointer.GetValue(owner);
                            bool panelLocked=PanelOwnsLook(owner,pawnId,cameraInput.GetValue(camera));
                            if (panelLocked)
                                HoldPanelAngles(pawnId,a,b);
                            else panelPawn = IntPtr.Zero;
                            float p = (float)pitch.GetValue(b), y = (float)yaw.GetValue(b), r = (float)roll.GetValue(b);
                            if(inputChords!=null){
                                bool quick=follow(pawnId,ownerId,-1,.016f,39)==1,cycle=follow(pawnId,ownerId,-1,.016f,40)==1;
                                inputChords.RetainScope(pawnId,ownerId,quick,cycle);
                                if(!inputChords.HasCaptured)inputChords=null;
                            }
                            SampleZoom(camera,pawnId,ownerId,dt);
                            SampleQuickAdjust(camera,pawnId,ownerId,dt);
                            SampleGamepadCycle(camera,pawnId,ownerId,dt);
                            try { SampleDynamicFov(camera,pawnId,ownerId,dt); }
                            catch { follow(pawnId,ownerId,0,dt,36); observe(31); }
                            SampleSurface(camera,pawnId,ownerId,dt);
                            MaintainAnimationRate(camera,pawnId,ownerId);
                            bool gravity=!NormalGravity(camera);
                            if(heldGravity!=gravity){ResetHeldView();heldGravity=gravity;}
                            if(gravity){
                                toGravity.Invoke(null,new object[]{b,gravityRotation});
                                p=(float)pitch.GetValue(gravityRotation);y=(float)yaw.GetValue(gravityRotation);r=(float)roll.GetValue(gravityRotation);
                            }
                            object inputObject=cameraInput.GetValue(camera);
                            if(inputObject!=null){
                                object actor=Read(inputObject,"ActorComp");
                                if(actor!=null)follow(pawnId,ownerId,(float)yawInGravity.Invoke(null,new object[]{Member(actor,"ActorRotationProxy")}),dt,8);
                            }
                            try { ObserveForm(pawn, pawnId, ownerId); } catch { foxComponent = null; form(pawnId, ownerId, IntPtr.Zero, 0); observe(-2); }
                            bool stable = HoldView(camera, pawnId, ownerId, dt, ref p, ref y, ref r);
                            ObserveLocomotion(camera, pawnId, ownerId, y, dt);
                            float cp, cy, cr;
                            int result = query(pawnId, ownerId, p, y, r, dt, out cp, out cy, out cr);
                            TickSensory(camera,pawn,owner,pawnId,ownerId,dt,result==2||result==3);
                            if (result == 1) {
                                float samplePitch=p, sampleYaw=y;
                                SampleShoulder(camera,pawnId,ownerId,dt,!gravity,ref samplePitch,ref sampleYaw,r,true);
                                if (!Finite(cp) || !Finite(cy) || !Finite(cr)) throw new InvalidOperationException("Nonfinite accepted rotation");
                                if (stable) { heldPitch = cp; heldYaw = cy; heldReady = true; }
                                if(gravity){
                                    Set(gravityRotation,cp,cy,cr);
                                    fromGravity.Invoke(null,new object[]{a,gravityRotation});fromGravity.Invoke(null,new object[]{b,gravityRotation});
                                    FollowGravityBody(camera,pawnId,ownerId,(float)pitch.GetValue(b),(float)yaw.GetValue(b),dt);
                                }else{FollowBody(camera,pawnId,ownerId,cy,dt);Set(a,cp,cy,cr);Set(b,cp,cy,cr);}
                                observe(1);
                            } else if (result == 2) {
                                // Shoulder limits commit both game targets, avoiding hidden excess pitch.
                                if (!Finite(cp) || !Finite(cy) || !Finite(cr)) throw new InvalidOperationException("Nonfinite shoulder rotation");
                                ReleaseAnimationRate();
                                ResetHeldView();SampleShoulder(camera,pawnId,ownerId,dt,!gravity,ref cp,ref cy,cr);
                                if(!TickCinema(camera,pawnId,ownerId)){
                                    if(gravity){Set(gravityRotation,cp,cy,cr);fromGravity.Invoke(null,new object[]{a,gravityRotation});fromGravity.Invoke(null,new object[]{b,gravityRotation});}
                                    else {Set(a,cp,cy,cr);Set(b,cp,cy,cr);}
                                }
                            } else if (result == 3) {
                                ReleaseAnimationRate();
                                ResetHeldView();
                                SampleShoulder(camera,pawnId,ownerId,dt,!gravity,ref p,ref y,r);
                                TickCinema(camera,pawnId,ownerId);
                            } else { ReleaseAnimationRate(); ResetHeldView(); observe(0); }
                            if(result!=2&&result!=3&&ReferenceEquals(camera,dofOwner))ReleaseCinema();
                            // Shoulder and POV can both update the arm after the initial sample.
                            if(panelLocked && panelPawn==pawnId && !dofCinema)HoldPanelAngles(pawnId,a,b);
                        } else { inputChords=null; ReleaseAnimationRate(); ReleaseSensoryFor(camera); }
                    } else { ReleaseAnimationRate(); ReleaseSensoryFor(camera); }
                } catch { ReleaseSensoryFor(camera); inputChords=null; faulted = true; try { EndReverseSprint(); } catch { observe(34); } try { ReleaseAnimationRate(); observe(-1); } catch { } }
                finally {
                    if(dofCinema){
                        float unused;
                        if(cinemaQuery(0,IntPtr.Zero,IntPtr.Zero,out unused,out unused,out unused,out unused)<0)ReleaseCinema();
                    }
                    reentered = false;
                }
            } else if (!reentered) { ReleaseSensory(); ReleaseCinema(); inputChords=null; ReleaseAnimationRate(); try { EndReverseSprint(); } catch { observe(34); } }
            if (!reentered && panelOwner != null && (faulted || camera == null || camera.GetType() != cameraType))
                UpdatePanelLook(null);
            original(camera, dt);
        }
    }
}
