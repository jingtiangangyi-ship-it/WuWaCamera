using System;
using System.Globalization;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace WuWaCamera {
    public static partial class ManagedViewGuard {
        [StructLayout(LayoutKind.Sequential)]
        public struct PaniniVec2 { public float X,Y; }
        [StructLayout(LayoutKind.Sequential)]
        public struct PaniniVec3D { public double X,Y,Z; }
        private delegate bool ProjectWorldToScreenDelegate(object player,ref PaniniVec3D worldPos,out PaniniVec2 screenPos,bool viewportRelative);
        private static ProjectWorldToScreenDelegate originalProjectWorldToScreen;

        [StructLayout(LayoutKind.Sequential)]
        private struct SensoryFrame {
            public ulong Sequence;
            public float X,Y,Z,Pitch,Yaw,Roll,Hfov,Focus,PaniniD;
            public int Flags;
        }
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate int SensoryQuery(IntPtr pawn,IntPtr controller,out SensoryFrame frame);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate void SensoryNotice(int owned,[MarshalAs(UnmanagedType.LPStr)] string message);
        private static SensoryQuery sensoryQuery;
        private static SensoryNotice sensoryNotice;
        private static FocusTrace sensoryTrace;
        private static EyeListener eyeListener;
        private const int PaniniFlag=1,ListenerFlag=8;
        private static MethodInfo sensoryWorld,sensoryWorldPtr,sensoryPhoto,sensoryViewportSize;
        private static object sensoryCamera;
        private static IntPtr sensoryPawn,sensoryOwner,sensoryWorldId;
        private static ulong sensorySequence,sensoryDiscard;
        private static bool sensoryFocusFailed;
        private static readonly FocusLens sensoryLens=new FocusLens();
        private const int FocusFlag=2,FocusAllowed=4;
        private static float sensoryLoggedDistance;
        private static int sensoryLogTick,sensoryLoggedState=-1;
        private static FocusSample sensoryLoggedSample;

        public static void InitializeSensory(IntPtr queryPointer,IntPtr noticePointer) {
            sensoryQuery=(SensoryQuery)Marshal.GetDelegateForFunctionPointer(queryPointer,typeof(SensoryQuery));
            sensoryNotice=(SensoryNotice)Marshal.GetDelegateForFunctionPointer(noticePointer,typeof(SensoryNotice));
            Assembly[] assemblies=ManagedCompatibility.Assemblies;
            BindSensory(assemblies[0],assemblies[2]);
        }
        private static void BindSensory(Assembly game,Assembly engine) {
            try {
                sensoryPhoto=SensoryMethod(game.GetType("UiBlueprintFunctionLibrary",true),"IsOpenPhotograph",true,typeof(bool));
                if(!dofBindingsReady)throw new MissingMemberException("Depth-of-field snapshot");
                sensoryTrace=new FocusTrace(engine);
            }catch(Exception error){ SensoryFailure("DoF","unavailable",error); }
            try {
                sensoryWorld=SensoryMethod(game.GetType("GlobalData",true),"get_World",true,engine.GetType("UnrealEngine.UWorld",true));
                sensoryWorldPtr=SensoryMethod(sensoryWorld.ReturnType,"get_NativePtr",false,typeof(IntPtr));
            }catch(Exception error){ SensoryFailure("World","unavailable",error); }
            try { eyeListener=new EyeListener(engine); }
            catch(Exception error){ SensoryFailure("Listener","unavailable",error); }
            try {
                Type pc=engine.GetType("UnrealEngine.APlayerController",true);
                Type intRef=typeof(int).MakeByRefType();
                sensoryViewportSize=SensoryMethod(pc,"GetViewportSize",false,typeof(void),intRef,intRef);
            }catch(Exception error){ SensoryFailure("Panini","viewport binding unavailable",error); }
        }
        public static void SetProjectWorldToScreenOriginal(IntPtr trampoline) {
            Type[] ptypes=new Type[]{typeof(object),typeof(PaniniVec3D).MakeByRefType(),typeof(PaniniVec2).MakeByRefType(),typeof(bool)};
            DynamicMethod method=new DynamicMethod("WuWaOriginalProjectWorldToScreen",typeof(bool),ptypes,typeof(ManagedViewGuard),true);
            ILGenerator il=method.GetILGenerator();
            il.Emit(OpCodes.Ldarg_0);
            il.Emit(OpCodes.Ldarg_1);
            il.Emit(OpCodes.Ldarg_2);
            il.Emit(OpCodes.Ldarg_3);
            il.Emit(OpCodes.Ldc_I8,trampoline.ToInt64());
            il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli,CallingConventions.Standard,typeof(bool),ptypes,null);
            il.Emit(OpCodes.Ret);
            originalProjectWorldToScreen=(ProjectWorldToScreenDelegate)method.CreateDelegate(typeof(ProjectWorldToScreenDelegate));
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static bool ProjectWorldToScreenDetour(object player,ref PaniniVec3D worldPos,out PaniniVec2 screenPos,bool viewportRelative) {
            bool ok=originalProjectWorldToScreen(player,ref worldPos,out screenPos,viewportRelative);
            if(ok&&PaniniTest.ProjActive){
                PaniniTest.ApplyForwardPixel(player,ref screenPos.X,ref screenPos.Y);
            }
            return ok;
        }
        private static MethodInfo SensoryMethod(Type target,string name,bool isStatic,Type result,params Type[] args) {
            MethodInfo method=target.GetMethod(name,BindingFlags.Public|(isStatic?BindingFlags.Static:BindingFlags.Instance),null,args,null);
            if(method==null||method.ReturnType!=result)throw new MissingMethodException(target.FullName,name);
            return method;
        }
        private static void SensoryLog(string message){if(sensoryNotice!=null)sensoryNotice(-1,message);}
        private static void SensoryFailure(string effect,string stage,Exception error){
            if(error is TargetInvocationException&&error.InnerException!=null)error=error.InnerException;
            SensoryLog("[FP_Sensory]["+effect+"] "+stage+" "+error.GetType().Name+" "+error.Message.Replace('\r',' ').Replace('\n',' '));
        }
        private static void ReleaseFocus(){
            if(OwnsSensory()){
                object component=dofComponent;
                if(RestoreDof())LogFocus(0,Environment.TickCount,component,0f);
                else{
                    sensoryFocusFailed=true;SensoryLog("[FP_Sensory][DoF] snapshot restore failed");
                }
            }
            sensoryLens.Reset();
        }
        private static bool OwnsSensory(){
            return dofOwned&&!dofCinema;
        }
        private sealed class EyeListener {
            private readonly MethodInfo set,clear,valid;
            private readonly ConstructorInfo vector,rotation;
            private object owner;
            private ulong lastSequence;
            private bool disabled;
            internal bool Owned { get { return owner!=null; } }

            internal EyeListener(Assembly engine) {
                Type pc=engine.GetType("UnrealEngine.APlayerController",true);
                Type position=engine.GetType("UnrealEngine.FVector",true);
                Type angles=engine.GetType("UnrealEngine.FRotator",true);
                Type[] triple={typeof(float),typeof(float),typeof(float)};
                vector=position.GetConstructor(triple);
                rotation=angles.GetConstructor(triple);
                if(vector==null||rotation==null)throw new MissingMethodException("Listener transform constructors");
                set=SensoryMethod(pc,"SetAudioListenerOverride",false,typeof(void),
                    engine.GetType("UnrealEngine.USceneComponent",true),position,angles);
                clear=SensoryMethod(pc,"ClearAudioListenerOverride",false,typeof(void));
                valid=SensoryMethod(pc,"IsValid",false,typeof(bool));
            }

            internal void Update(object controller,SensoryFrame frame) {
                if(disabled||lastSequence==frame.Sequence)return;
                try {
                    // The committed view and UE's unattached listener use the same rebased FVector.
                    object location=vector.Invoke(new object[]{frame.X,frame.Y,frame.Z});
                    object angles=rotation.Invoke(new object[]{frame.Pitch,frame.Yaw,frame.Roll});
                    set.Invoke(controller,new object[]{null,location,angles});
                    owner=controller;
                    lastSequence=frame.Sequence;
                } catch(Exception error) {
                    disabled=true;
                    SensoryFailure("Listener","disabled",error);
                    Release();
                }
            }
            internal void Release() {
                if(!Owned)return;
                try {
                    if((bool)valid.Invoke(owner,null))clear.Invoke(owner,null);
                } catch(Exception error) {
                    disabled=true;
                    SensoryFailure("Listener","release failed",error);
                }
                owner=null;
                lastSequence=0;
            }
        }

        private static class PaniniTest {
            private const string Name="r.Upscale.Panini.D";
            private const float DefaultStrength=0.18f;
            private static float original,applied,projD,projS,projFit,projHfov,projVpW,projVpH;
            private static bool attempted;
            private static int vpRefreshTick,liveLogTick;
            private static object projController;
            private static readonly object[] vpArgs=new object[]{0,0};
            internal static volatile bool ProjActive;
            internal static long ProjRewrites;
            internal static bool Owned {get;private set;}

            private static float ClampStrength(float value){
                if(float.IsNaN(value)||float.IsInfinity(value)||value<=0.001f)return DefaultStrength;
                return value<0.05f?0.05f:(value>0.50f?0.50f:value);
            }
            private static void RefreshViewport(object controller,bool force){
                if(controller==null||sensoryViewportSize==null)return;
                if(!force&&projVpW>1f&&projVpH>1f&&(++vpRefreshTick%15)!=0)return;
                try {
                    vpArgs[0]=0;vpArgs[1]=0;
                    sensoryViewportSize.Invoke(controller,vpArgs);
                    int w=(int)vpArgs[0],h=(int)vpArgs[1];
                    if(w>1&&h>1){projVpW=w;projVpH=h;}
                }catch{}
            }
            private static void SyncProjection(float hfov,object controller,bool forceViewport){
                projController=controller;
                RefreshViewport(controller,forceViewport);
                projD=applied;
                projHfov=hfov;
                ProjActive=Owned&&projD>0.0005f&&projVpW>1f&&projVpH>1f&&projHfov>10f&&projHfov<175f;
            }
            internal static bool ApplyForwardPixel(object player,ref float sx,ref float sy){
                if(!ProjActive)return false;
                if(projController!=null&&player!=null&&!ReferenceEquals(player,projController))return false;
                float d=projD,s=projS,fitParam=projFit,hfov=projHfov,vw=projVpW,vh=projVpH;
                if(!(d>0.0005f)||!(vw>1f)||!(vh>1f)||!(hfov>10f&&hfov<175f))return false;
                if(float.IsNaN(sx)||float.IsInfinity(sx)||float.IsNaN(sy)||float.IsInfinity(sy))return false;
                float nx=(sx/vw)*2f-1f;
                float ny=1f-(sy/vh)*2f;
                if(Math.Abs(nx)>8f||Math.Abs(ny)>8f)return false;
                double t=Math.Tan(hfov*0.008726646259971648);
                if(!(t>0.01)||double.IsNaN(t)||double.IsInfinity(t))return false;
                double x=nx*t;
                double cosPhi=1.0/Math.Sqrt(1.0+x*x);
                double cosEdge=1.0/Math.Sqrt(1.0+t*t);
                double sPt=(d+1.0)/(d+cosPhi);
                double sEdge=(d+1.0)/(d+cosEdge);
                double rawX=sPt*cosPhi;
                double rawY=sPt*((1.0-s)*cosPhi+s);
                double edgeX=sEdge*cosEdge;
                double edgeY=sEdge*((1.0-s)*cosEdge+s);
                double edgeMin=edgeX<edgeY?edgeX:edgeY;
                if(!(edgeMin>0.001)||double.IsNaN(edgeMin)||double.IsInfinity(edgeMin))return false;
                double sf=fitParam<0f?0.0:(fitParam>1f?1.0:(double)fitParam);
                double fit=1.0+(1.0/edgeMin-1.0)*sf;
                double nxOut=nx*rawX*fit;
                double nyOut=ny*rawY*fit;
                if(double.IsNaN(nxOut)||double.IsInfinity(nxOut)||double.IsNaN(nyOut)||double.IsInfinity(nyOut))return false;
                sx=(float)((nxOut+1.0)*0.5*vw);
                sy=(float)((1.0-nyOut)*0.5*vh);
                ++ProjRewrites;
                return true;
            }
            internal static void Update(bool active,float hfov,float targetD,object controller){
                if(!active){Release();return;}
                float target=ClampStrength(targetD);
                if(attempted){
                    if(!Owned)return;
                    if(Math.Abs(target-applied)>0.001f){
                        try {
                            float current=getCvarFloat(Name);
                            if(!(Math.Abs(current-applied)<=0.0005f)){
                                Owned=false;ProjActive=false;projController=null;
                                SensoryLog("[FP_Sensory][Panini] external D preserved="+current.ToString(CultureInfo.InvariantCulture));
                                return;
                            }
                            setCvarFloat(Name,target);
                            float updated=getCvarFloat(Name);
                            if(Math.Abs(updated-target)<=0.0005f){
                                applied=updated;
                                int tick=Environment.TickCount;
                                if(tick-liveLogTick>=400){
                                    liveLogTick=tick;
                                    SensoryLog(string.Format(CultureInfo.InvariantCulture,
                                        "[FP_Sensory][Panini] updated D={0} hfov={1:F2} vp={2:F0}x{3:F0} rewrites={4}",
                                        applied,hfov,projVpW,projVpH,ProjRewrites));
                                }
                            }else{
                                Owned=false;ProjActive=false;projController=null;
                                SensoryLog("[FP_Sensory][Panini] update rejected D="+updated.ToString(CultureInfo.InvariantCulture));
                                return;
                            }
                        }catch(Exception error){
                            SensoryFailure("Panini","update failed",error);
                            Restore();return;
                        }
                    }
                    SyncProjection(hfov,controller,false);
                    return;
                }
                attempted=true;
                try {
                    if(getCvarFloat==null||setCvarFloat==null){
                        SensoryLog("[FP_Sensory][Panini] float binding missing get="+(getCvarFloat!=null)+" set="+(setCvarFloat!=null));return;
                    }
                    original=getCvarFloat(Name);
                    if(!(original>=0f&&original<=0.01f)){
                        SensoryLog("[FP_Sensory][Panini] skipped existing D="+original.ToString(CultureInfo.InvariantCulture));return;
                    }
                    float s=getCvarFloat("r.Upscale.Panini.S");
                    float fit=getCvarFloat("r.Upscale.Panini.ScreenFit");
                    projS=s;projFit=fit;applied=target;
                    Owned=true;
                    setCvarFloat(Name,target);
                    float current=getCvarFloat(Name);
                    Owned=Math.Abs(current-target)<=0.0005f;
                    if(Owned){applied=current;SyncProjection(hfov,controller,true);}
                    else{ProjActive=false;projController=null;}
                    SensoryLog(string.Format(CultureInfo.InvariantCulture,
                        "[FP_Sensory][Panini] {0} before={1} D={2} S={3} ScreenFit={4} hfov={5:F2} vp={6:F0}x{7:F0}",
                        Owned?"applied":"rejected",original,current,s,fit,hfov,projVpW,projVpH));
                }catch(Exception error){
                    SensoryFailure("Panini","apply failed",error);
                    Restore();
                }
            }
            internal static void Release(){
                attempted=false;
                ProjActive=false;
                projController=null;
                Restore();
            }
            private static void Restore(){
                ProjActive=false;
                projController=null;
                if(!Owned)return;
                Owned=false;
                try {
                    float current=getCvarFloat(Name);
                    if(!(Math.Abs(current-applied)<=0.0005f)){
                        SensoryLog("[FP_Sensory][Panini] external D preserved="+current.ToString(CultureInfo.InvariantCulture));return;
                    }
                    setCvarFloat(Name,original);
                    float restored=getCvarFloat(Name);
                    SensoryLog("[FP_Sensory][Panini] "+(Math.Abs(restored-original)<=0.0005f?"released":"restore rejected")+
                        " D="+restored.ToString(CultureInfo.InvariantCulture)+" rewrites="+ProjRewrites);
                }catch(Exception error){SensoryFailure("Panini","restore failed",error);}
            }
        }

        private static bool HasSensoryOverride(){
            return PaniniTest.Owned||OwnsSensory()||(eyeListener!=null&&eyeListener.Owned);
        }
        private static void ReleaseSensoryFor(object camera){
            if(ReferenceEquals(camera,sensoryCamera))ReleaseSensory();
        }
        public static void ReleaseSensory(){
            if(sensoryCamera==null&&!HasSensoryOverride())return;
            PaniniTest.Release();
            if(eyeListener!=null)eyeListener.Release();
            ReleaseFocus();
            sensoryCamera=null;sensoryPawn=sensoryOwner=sensoryWorldId=IntPtr.Zero;
            if(sensoryNotice!=null)sensoryNotice(0,null);
        }
        private static void TickSensory(object camera,object pawn,object owner,IntPtr pawnId,IntPtr ownerId,float dt,bool shoulder) {
            if(sensoryQuery==null)return;
            SensoryFrame frame=new SensoryFrame();
            int state=shoulder?-1:sensoryQuery(pawnId,ownerId,out frame);
            if(state!=1){
                if(state<0)ReleaseSensory();
                else ReleaseSensoryFor(camera);
                return;
            }
            if(sensoryDiscard==frame.Sequence)return;
            IntPtr worldId=IntPtr.Zero;
            if(sensoryWorldPtr!=null){
                try {
                    object world=sensoryWorld.Invoke(null,null);
                    if(world!=null)worldId=(IntPtr)sensoryWorldPtr.Invoke(world,null);
                }catch(Exception error){
                    sensoryWorldPtr=null;SensoryFailure("World","read failed",error);
                }
                if(sensoryWorldPtr!=null&&worldId==IntPtr.Zero){ReleaseSensory();return;}
            }
            if(sensoryCamera!=null&&(!ReferenceEquals(sensoryCamera,camera)||sensoryPawn!=pawnId||
                sensoryOwner!=ownerId||sensoryWorldId!=worldId)){
                sensoryDiscard=sensoryWorldId!=worldId?frame.Sequence:sensorySequence;
                ReleaseSensory();
                if(sensoryDiscard==frame.Sequence)return;
            }
            sensoryCamera=camera;sensoryPawn=pawnId;sensoryOwner=ownerId;sensoryWorldId=worldId;sensorySequence=frame.Sequence;
            bool photo=false;
            if(sensoryPhoto!=null){
                try { photo=(bool)sensoryPhoto.Invoke(null,null); }
                catch(Exception error){
                    sensoryPhoto=null;sensoryFocusFailed=true;
                    SensoryFailure("DoF","photo state unavailable",error);
                }
            }
            bool previouslyOwned=HasSensoryOverride();
            PaniniTest.Update((frame.Flags&PaniniFlag)!=0&&!photo&&sensoryPhoto!=null&&!dofCinema&&worldId!=IntPtr.Zero,frame.Hfov,frame.PaniniD,owner);
            if(eyeListener!=null){
                if((frame.Flags&ListenerFlag)!=0&&!photo&&sensoryPhoto!=null&&worldId!=IntPtr.Zero)
                    eyeListener.Update(owner,frame);
                else eyeListener.Release();
            }
            if(dofCinema||sensoryTrace==null||sensoryFocusFailed||(frame.Flags&FocusFlag)==0)ReleaseFocus();
            else {
                try {
                    bool observing=!photo&&(frame.Flags&FocusAllowed)!=0;
                    if(sensoryLens.Step(observing,dt,frame.Focus,frame.Pitch,delegate {
                        sensoryLens.Sample=sensoryTrace.Measure(pawn,frame);
                        return sensoryLens.Sample.Hits==0?float.PositiveInfinity:sensoryLens.Sample.Depth;
                    })){
                        if(WriteDof(camera,false,sensoryLens.Fstop,sensoryLens.Distance,sensoryLens.Amount,sensoryLens.Radius)){
                            LogFocus(observing?2:1,Environment.TickCount,dofComponent,frame.Pitch);
                        }else{
                            sensoryFocusFailed=true;
                            SensoryLog("[FP_Sensory][DoF] camera post-process settings unavailable");
                            ReleaseFocus();
                        }
                    }else ReleaseFocus();
                }catch(Exception error){
                    sensoryFocusFailed=true;SensoryFailure("DoF","disabled",error);ReleaseFocus();
                }
            }
            bool owned=HasSensoryOverride();
            if(owned!=previouslyOwned&&sensoryNotice!=null)sensoryNotice(owned?1:0,null);
        }

        private static void LogFocus(int state,int tick,object component,float pitch){
            FocusSample sample=sensoryLens.Sample;
            bool changed=Math.Abs(sensoryLoggedDistance-sample.Depth)>50||sample.Hits!=sensoryLoggedSample.Hits||
                sample.NpcHits!=sensoryLoggedSample.NpcHits||sample.Raw!=sensoryLoggedSample.Raw||
                sample.Penetrating!=sensoryLoggedSample.Penetrating||sample.ObjectPenetrating!=sensoryLoggedSample.ObjectPenetrating||
                sample.Source!=sensoryLoggedSample.Source||sample.Actor!=sensoryLoggedSample.Actor||sample.Component!=sensoryLoggedSample.Component;
            if(state==sensoryLoggedState&&(unchecked((uint)(tick-sensoryLogTick))<3000||!changed))return;
            sensoryLogTick=tick;sensoryLoggedDistance=sample.Depth;sensoryLoggedState=state;sensoryLoggedSample=sample;
            float distance=sensoryLens.Distance,fstop=sensoryLens.Fstop,amount=sensoryLens.Amount,radius=sensoryLens.Radius;
            bool readback=false;
            if(component!=null){
                try{
                    object actual=postProcessProperty.GetValue(component,null);
                    float actualFstop=(float)dofFields[0].GetValue(actual,null);
                    float actualDistance=(float)dofFields[2].GetValue(actual,null);
                    float actualAmount=(float)dofFields[4].GetValue(actual,null);
                    float actualRadius=(float)dofFields[6].GetValue(actual,null);
                    fstop=actualFstop;distance=actualDistance;amount=actualAmount;radius=actualRadius;readback=true;
                }catch(Exception error){SensoryFailure("DoF","readback unavailable",error);}
            }
            SensoryLog(string.Format(CultureInfo.InvariantCulture,
                "[FP_Sensory][DoF] chan={0} raw_hits={1} pen={2} hits={3} npc_hits={4} scene_cm={5:0.0} npc_cm={6:0.0} ray_cm={7:0.0} dist_cm={8:0.0} pitch={9:0.0} fstop={10:0.00} amount={11:0.000} radius={12:0.00} state={13} readback={14} vis_cm={15:0.0} obj_pen={16} obj_hits={4} src={17} actor={18} comp={19}",
                sample.Channel,sample.Raw,sample.Penetrating,sample.Hits,sample.NpcHits,sample.SceneDepth,sample.NpcDepth,
                sample.Depth,distance,pitch,fstop,amount,radius,
                state==2?"focus":state==1?"release":"restored",readback?1:0,sample.VisibilityDepth,
                sample.ObjectPenetrating,sample.Source??"scene",sample.Actor??"-",sample.Component??"-"));
        }

        private struct TraceVector {
            internal double X,Y,Z;
            internal TraceVector(double x,double y,double z){X=x;Y=y;Z=z;}
            internal static TraceVector Add(TraceVector a,TraceVector b,double scale){
                return new TraceVector(a.X+b.X*scale,a.Y+b.Y*scale,a.Z+b.Z*scale);
            }
        }
        private struct FocusSample {
            internal int Channel,Raw,Penetrating,Hits,NpcHits,ObjectPenetrating;
            internal float SceneDepth,NpcDepth,VisibilityDepth,Depth;
            internal string Source,Actor,Component;
        }
        private sealed class FocusTrace {
            private const double RayLength=12000, VisibilityLength=600, Push=42, Clearance=45, ConeAngle=1.2*Math.PI/180;
            private readonly Type hitType,ignoreType,traceChannel,objectArrayType;
            private readonly MethodInfo trace,objectTrace,add,addObjectType,local,absolute,hitTime,penetrating,convertChannel,unwrapChannel,convertObject;
            private readonly ConstructorInfo vector;
            private readonly object cameraCollision,visibilityCollision,pawnCollision,physicsCollision,draw;
            private readonly MethodInfo attachedActors,actorCount,actorAt,hitActor,hitComponent,weakActor,weakComponent,getName;
            private object channel,visibilityChannel;
            private object[] resolvedObjectTypes;
            private bool objectTraceDisabled,visibilityDisabled,attachmentsDisabled;
            private readonly FieldInfo[] localAxes,absoluteAxes;
            private readonly float[] sceneDistances=new float[5];
            private readonly float[] npcDistances=new float[5];
            internal FocusTrace(Assembly engine){
                Type obj=engine.GetType("UnrealEngine.UObject",true);
                Type actor=engine.GetType("UnrealEngine.AActor",true);
                Type worldVector=engine.GetType("UnrealEngine.FVectorDouble",true);
                Type renderVector=engine.GetType("UnrealEngine.FVector",true);
                Type system=engine.GetType("UnrealEngine.UKismetSystemLibrary",true);
                Type kuro=engine.GetType("UnrealEngine.UKuroStaticLibrary",true);
                traceChannel=engine.GetType("UnrealEngine.ETraceTypeQuery",true);
                Type collision=engine.GetType("UnrealEngine.ECollisionChannel",true);
                Type wrapped=engine.GetType("UnrealEngine.TEnumAsByte`1",true).MakeGenericType(traceChannel);
                convertChannel=SensoryMethod(kuro,"ConvertToTraceType",true,wrapped,collision);
                foreach(MethodInfo method in wrapped.GetMethods(BindingFlags.Public|BindingFlags.Static)){
                    if(method.Name=="op_Implicit"&&method.ReturnType==traceChannel){
                        ParameterInfo[] args=method.GetParameters();
                        if(args.Length==1&&args[0].ParameterType==wrapped){unwrapChannel=method;break;}
                    }
                }
                if(unwrapChannel==null)throw new MissingMethodException(wrapped.FullName,"op_Implicit to "+traceChannel.Name);
                cameraCollision=Enum.Parse(collision,"ECC_Camera");
                Type debug=engine.GetType("UnrealEngine.EDrawDebugTrace",true);
                Type color=typeof(Nullable<>).MakeGenericType(engine.GetType("UnrealEngine.FLinearColor",true));
                ignoreType=engine.GetType("UnrealEngine.TArray`1",true).MakeGenericType(actor);
                hitType=engine.GetType("UnrealEngine.FHitResult",true);
                trace=SensoryMethod(system,"D_LineTraceSingle",true,typeof(bool),obj,worldVector,worldVector,traceChannel,
                    typeof(bool),ignoreType.MakeByRefType(),debug,hitType.MakeByRefType(),typeof(bool),color,color,typeof(float));
                add=SensoryMethod(ignoreType,"Add",false,typeof(void),actor);
                hitTime=SensoryMethod(hitType,"get_Time",false,typeof(float));
                penetrating=SensoryMethod(hitType,"get_bStartPenetrating",false,typeof(bool));
                local=SensoryMethod(actor,"K2_GetActorLocation",false,renderVector);
                absolute=SensoryMethod(actor,"D_K2_GetActorLocation",false,worldVector);
                vector=worldVector.GetConstructor(new Type[]{typeof(double),typeof(double),typeof(double)});
                if(vector==null||ignoreType.GetConstructor(Type.EmptyTypes)==null||hitType.GetConstructor(Type.EmptyTypes)==null||
                    !typeof(IDisposable).IsAssignableFrom(ignoreType)||!typeof(IDisposable).IsAssignableFrom(hitType))
                    throw new MissingMethodException("Focus trace native wrapper lifecycle");
                localAxes=Axes(renderVector,typeof(float));absoluteAxes=Axes(worldVector,typeof(double));
                draw=Enum.Parse(debug,"None");
                // Soft-bind NPC/Pawn object trace so NPC faces focus sharply instead of passing through ECC_Camera.
                try {
                    Type objectTypeQuery=engine.GetType("UnrealEngine.EObjectTypeQuery",true);
                    Type wrappedObject=engine.GetType("UnrealEngine.TEnumAsByte`1",true).MakeGenericType(objectTypeQuery);
                    objectArrayType=engine.GetType("UnrealEngine.TArray`1",true).MakeGenericType(wrappedObject);
                    convertObject=SensoryMethod(kuro,"ConvertToObjectType",true,wrappedObject,collision);
                    objectTrace=SensoryMethod(system,"D_LineTraceSingleForObjects",true,typeof(bool),obj,worldVector,worldVector,
                        objectArrayType.MakeByRefType(),typeof(bool),ignoreType.MakeByRefType(),debug,hitType.MakeByRefType(),
                        typeof(bool),color,color,typeof(float));
                    addObjectType=SensoryMethod(objectArrayType,"Add",false,typeof(void),wrappedObject);
                    if(objectArrayType.GetConstructor(Type.EmptyTypes)==null||!typeof(IDisposable).IsAssignableFrom(objectArrayType))
                        throw new MissingMethodException("ObjectType array lifecycle");
                    pawnCollision=Enum.Parse(collision,"ECC_Pawn");
                    physicsCollision=Enum.Parse(collision,"ECC_PhysicsBody");
                }catch(Exception error){
                    objectTrace=null;objectArrayType=null;convertObject=null;addObjectType=null;
                    SensoryFailure("DoF","npc object binding unavailable",error);
                }
                try{
                    visibilityCollision=Enum.Parse(collision,"ECC_Visibility");
                }catch(ArgumentException error){
                    SensoryFailure("DoF","visibility binding unavailable",error);
                }
                try{
                    attachedActors=SensoryMethod(actor,"GetAttachedActors",false,typeof(void),ignoreType.MakeByRefType(),typeof(bool));
                    actorCount=SensoryMethod(ignoreType,"get_Count",false,typeof(int));
                    actorAt=SensoryMethod(ignoreType,"get_Item",false,actor,typeof(int));
                }catch(MissingMethodException error){
                    attachedActors=null;
                    SensoryFailure("DoF","attachments binding unavailable",error);
                }
                try{
                    Type component=engine.GetType("UnrealEngine.UPrimitiveComponent",true);
                    Type weak=engine.GetType("UnrealEngine.TWeakObjectPtr`1",true);
                    Type actorPointer=weak.MakeGenericType(actor),componentPointer=weak.MakeGenericType(component);
                    hitActor=SensoryMethod(hitType,"get_Actor",false,actorPointer);
                    hitComponent=SensoryMethod(hitType,"get_Component",false,componentPointer);
                    weakActor=SensoryMethod(actorPointer,"Get",false,actor);
                    weakComponent=SensoryMethod(componentPointer,"Get",false,component);
                    getName=SensoryMethod(obj,"GetName",false,typeof(string));
                }catch(Exception error){
                    getName=null;
                    SensoryFailure("DoF","hit diagnostics binding unavailable",error);
                }
            }
            private static FieldInfo[] Axes(Type type,Type scalar){
                FieldInfo[] fields={type.GetField("X"),type.GetField("Y"),type.GetField("Z")};
                foreach(FieldInfo field in fields)if(field==null||field.FieldType!=scalar)throw new MissingFieldException(type.FullName,"XYZ");
                return fields;
            }
            private static TraceVector Read(FieldInfo[] fields,object v){
                return new TraceVector(Convert.ToDouble(fields[0].GetValue(v)),Convert.ToDouble(fields[1].GetValue(v)),Convert.ToDouble(fields[2].GetValue(v)));
            }
            private object Box(TraceVector v){return vector.Invoke(new object[]{v.X,v.Y,v.Z});}
            private struct Hit {
                internal bool Raw,Penetrating;
                internal float Depth;
                internal string Actor,Component;
                internal object ActorObj;
            }
            private static Hit Miss(){return new Hit{Depth=float.PositiveInfinity};}
            private static bool ContainsIgnoreCase(string text,string token){
                return !string.IsNullOrEmpty(text)&&text.IndexOf(token,StringComparison.OrdinalIgnoreCase)>=0;
            }
            internal static bool IsIgnoredFocusProxy(string actorName,string compName){
                return ContainsIgnoreCase(actorName,"PhysicInteractProxy")||
                    ContainsIgnoreCase(actorName,"InteractProxy")||
                    ContainsIgnoreCase(actorName,"TriggerVolume")||
                    ContainsIgnoreCase(actorName,"TriggerBox")||
                    ContainsIgnoreCase(actorName,"TriggerSphere")||
                    ContainsIgnoreCase(compName,"DetectSphere")||
                    ContainsIgnoreCase(compName,"InteractProxy");
            }
            private object HitObject(MethodInfo field,MethodInfo dereference,object hit){
                try{return dereference.Invoke(field.Invoke(hit,null),null);}
                catch(Exception){return null;} // Hit identity may disappear during world changes.
            }
            private string ObjectName(object target){
                if(target==null||getName==null)return null;
                try{return ((string)getName.Invoke(target,null)).Replace(' ','_').Replace('\r','_').Replace('\n','_');}
                catch(Exception){return null;}
            }
            private Hit SampleHit(MethodInfo fn,object[] args,double projectedSpan,double offset,bool identify,ref FocusSample sample){
                Hit result=Miss();
                using(IDisposable hit=(IDisposable)Activator.CreateInstance(hitType)){
                    args[7]=hit;
                    if(!(bool)fn.Invoke(null,args))return result;
                    result.Raw=true;
                    ++sample.Raw;
                    result.Penetrating=(bool)penetrating.Invoke(args[7],null);
                    if(result.Penetrating)++sample.Penetrating;
                    else{
                        float time=(float)hitTime.Invoke(args[7],null);
                        if(time>0&&time<=1)result.Depth=(float)(offset+time*projectedSpan);
                    }
                    if(identify&&getName!=null){
                        result.ActorObj=HitObject(hitActor,weakActor,args[7]);
                        result.Actor=ObjectName(result.ActorObj);
                        result.Component=ObjectName(HitObject(hitComponent,weakComponent,args[7]));
                    }
                }
                return result;
            }
            private Hit SampleHitFiltered(MethodInfo fn,object[] args,double projectedSpan,double offset,bool identify,IDisposable ignoreList,ref FocusSample sample){
                const int maxProxySkips=4;
                Hit result=Miss();
                object lastIgnored=null;
                for(int attempt=0;attempt<=maxProxySkips;attempt++){
                    result=SampleHit(fn,args,projectedSpan,offset,identify||getName!=null,ref sample);
                    if(!result.Raw||!IsIgnoredFocusProxy(result.Actor,result.Component))return result;
                    if(attempt==maxProxySkips||result.ActorObj==null||ignoreList==null||ReferenceEquals(result.ActorObj,lastIgnored))
                        return Miss();
                    lastIgnored=result.ActorObj;
                    try{add.Invoke(ignoreList,new object[]{result.ActorObj});}
                    catch(Exception){return Miss();}
                }
                return Miss();
            }
            private object ResolveChannel(object collision){
                object wrapped=convertChannel.Invoke(null,new object[]{collision});
                object resolved=unwrapChannel.Invoke(null,new object[]{wrapped});
                string name=Enum.GetName(traceChannel,resolved);
                if(name==null||!name.StartsWith("TraceTypeQuery",StringComparison.Ordinal)||!Char.IsDigit(name[name.Length-1]))
                    throw new InvalidOperationException(collision+" returned an invalid trace query: "+resolved);
                return resolved;
            }
            private void AddAttachments(object pawn,IDisposable ignore){
                if(attachedActors==null||attachmentsDisabled)return;
                try{
                    using(IDisposable attached=(IDisposable)Activator.CreateInstance(ignoreType)){
                        object[] args={attached,true};
                        attachedActors.Invoke(pawn,args);
                        int count=(int)actorCount.Invoke(args[0],null);
                        for(int i=0;i<count;i++){
                            object actor=actorAt.Invoke(args[0],new object[]{i});
                            if(actor!=null)add.Invoke(ignore,new object[]{actor});
                        }
                    }
                }catch(TargetInvocationException error){
                    attachmentsDisabled=true;
                    SensoryFailure("DoF","attachments read failed",error);
                }
            }
            internal FocusSample Measure(object pawn,SensoryFrame frame){
                // Channel indices come from the active collision profile on the game thread.
                if(channel==null)channel=ResolveChannel(cameraCollision);
                if(!objectTraceDisabled&&objectTrace!=null&&resolvedObjectTypes==null){
                    try{
                        object pawnObj=convertObject.Invoke(null,new object[]{pawnCollision});
                        object physObj=convertObject.Invoke(null,new object[]{physicsCollision});
                        resolvedObjectTypes=new object[]{pawnObj,physObj};
                    }catch(Exception error){
                        objectTraceDisabled=true;
                        SensoryFailure("DoF","npc object trace disabled",error);
                    }
                }
                FocusSample sample=new FocusSample{VisibilityDepth=8000,Source="scene"};
                sample.Channel=Convert.ToInt32(channel);
                // Only endpoints need the logical origin. Hit time is dimensionless.
                TraceVector eye=new TraceVector(frame.X,frame.Y,frame.Z);
                TraceVector origin=TraceVector.Add(Read(absoluteAxes,absolute.Invoke(pawn,null)),Read(localAxes,local.Invoke(pawn,null)),-1);
                TraceVector start=TraceVector.Add(eye,origin,1);
                const double rad=Math.PI/180;
                double p=frame.Pitch*rad,y=frame.Yaw*rad,r=frame.Roll*rad;
                double cp=Math.Cos(p),sp=Math.Sin(p),cy=Math.Cos(y),sy=Math.Sin(y),cr=Math.Cos(r),sr=Math.Sin(r);
                TraceVector forward=new TraceVector(cp*cy,cp*sy,sp);
                TraceVector right=new TraceVector(sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp);
                TraceVector up=new TraceVector(-cr*sp*cy-sr*sy,-cr*sp*sy+sr*cy,cr*cp);
                double cone=Math.Sin(ConeAngle),axis=Math.Cos(ConeAngle);
                int sceneCount=0,npcCount=0;
                Hit sceneCenter=Miss(),objectCenter=Miss(),objectPenetration=Miss(),visibility=Miss(),visibilityPenetration=Miss();
                using(IDisposable sceneIgnore=(IDisposable)Activator.CreateInstance(ignoreType))
                using(IDisposable actorIgnore=(IDisposable)Activator.CreateInstance(ignoreType)){
                    add.Invoke(sceneIgnore,new object[]{pawn});
                    add.Invoke(actorIgnore,new object[]{pawn});
                    AddAttachments(pawn,actorIgnore);
                    IDisposable objectTypes=null;
                    try{
                        if(!objectTraceDisabled&&resolvedObjectTypes!=null){
                            objectTypes=(IDisposable)Activator.CreateInstance(objectArrayType);
                            for(int k=0;k<resolvedObjectTypes.Length;k++)
                                addObjectType.Invoke(objectTypes,new object[]{resolvedObjectTypes[k]});
                        }
                        object startBox=Box(start);
                        object pushedBox=Box(TraceVector.Add(start,forward,Push));
                        object[] sceneArgs={pawn,startBox,null,channel,false,sceneIgnore,draw,null,true,null,null,0f};
                        object[] npcArgs=objectTypes!=null
                            ?new object[]{pawn,startBox,null,objectTypes,false,actorIgnore,draw,null,true,null,null,0f}
                            :null;
                        bool canPush=false;
                        for(int i=0;i<5;i++){
                            bool center=i==0;
                            double cosine=i==0?1:axis;
                            TraceVector end=TraceVector.Add(start,forward,RayLength*cosine);
                            if(i!=0)end=TraceVector.Add(end,i<=2?right:up,(i%2==1?1:-1)*RayLength*cone);
                            object endBox=Box(end);
                            sceneArgs[2]=endBox;
                            Hit scene=SampleHit(trace,sceneArgs,RayLength*cosine,0,center,ref sample);
                            if(center){
                                sceneCenter=scene;
                                canPush=!scene.Raw||(Finite(scene.Depth)&&scene.Depth>Clearance);
                            }
                            if(Finite(scene.Depth))sceneDistances[sceneCount++]=scene.Depth;
                            if(npcArgs!=null&&!objectTraceDisabled){
                                try{
                                    npcArgs[1]=startBox;
                                    npcArgs[2]=endBox;
                                    Hit npc=SampleHitFiltered(objectTrace,npcArgs,RayLength*cosine,0,center,actorIgnore,ref sample);
                                    if(npc.Penetrating){
                                        ++sample.ObjectPenetrating;
                                        if(center)objectPenetration=npc;
                                        if(canPush){
                                            npcArgs[1]=pushedBox;
                                            npc=SampleHitFiltered(objectTrace,npcArgs,RayLength*cosine-Push,Push,center,actorIgnore,ref sample);
                                            if(npc.Penetrating)++sample.ObjectPenetrating;
                                        }
                                    }
                                    if(center)objectCenter=npc;
                                    if(Finite(npc.Depth))npcDistances[npcCount++]=npc.Depth;
                                }catch(Exception error){
                                    objectTraceDisabled=true;
                                    SensoryFailure("DoF","npc object trace runtime disabled",error);
                                }
                            }
                        }
                        bool centerUsable=!sceneCenter.Raw||Finite(sceneCenter.Depth);
                        bool centerObject=Finite(objectCenter.Depth)&&objectCenter.Depth<=sceneCenter.Depth+5;
                        if(centerUsable&&!centerObject&&visibilityCollision!=null&&!visibilityDisabled){
                            try{
                                if(visibilityChannel==null)visibilityChannel=ResolveChannel(visibilityCollision);
                                object[] args={pawn,startBox,Box(TraceVector.Add(start,forward,VisibilityLength)),visibilityChannel,
                                    false,actorIgnore,draw,null,true,null,null,0f};
                                visibility=SampleHitFiltered(trace,args,VisibilityLength,0,true,actorIgnore,ref sample);
                                if(visibility.Penetrating&&canPush){
                                    visibilityPenetration=visibility;
                                    args[1]=pushedBox;
                                    visibility=SampleHitFiltered(trace,args,VisibilityLength-Push,Push,true,actorIgnore,ref sample);
                                }
                            }catch(Exception error){
                                visibilityDisabled=true;
                                SensoryFailure("DoF","visibility trace disabled",error);
                            }
                        }
                    }finally{
                        if(objectTypes!=null)objectTypes.Dispose();
                    }
                }
                sample.NpcHits=npcCount;
                sample.SceneDepth=MedianFocus(sceneDistances,sceneCount);
                sample.NpcDepth=Finite(objectCenter.Depth)?objectCenter.Depth:MedianFocus(npcDistances,npcCount);
                if(Finite(visibility.Depth))sample.VisibilityDepth=visibility.Depth;
                sample.Depth=sample.SceneDepth;
                sample.Hits=sceneCount;
                Hit diagnostic=objectPenetration.Raw?objectPenetration:(visibilityPenetration.Raw?visibilityPenetration:sceneCenter);
                if((!sceneCenter.Raw||Finite(sceneCenter.Depth))&&Finite(objectCenter.Depth)&&objectCenter.Depth<=sceneCenter.Depth+5){
                    sample.Source="obj";
                    // NPC CollisionCylinder sits ~35 cm in front of the actual face; offset inward without crossing the wall behind.
                    float objDepth=objectCenter.Depth;
                    if(ContainsIgnoreCase(objectCenter.Component,"CollisionCylinder")){
                        objDepth+=35f;
                        if(Finite(sceneCenter.Depth)&&sceneCenter.Depth>5f)objDepth=Math.Min(objDepth,sceneCenter.Depth-5f);
                    }
                    sample.Depth=objDepth;diagnostic=objectCenter;
                }else if(Finite(visibility.Depth)&&visibility.Depth<=sceneCenter.Depth-15){
                    sample.Source="vis";sample.Depth=visibility.Depth;diagnostic=visibility;
                }
                if(sample.Source!="scene"&&sample.Hits==0)sample.Hits=1;
                sample.Actor=diagnostic.Actor;
                sample.Component=diagnostic.Component;
                return sample;
            }
        }
        private static float MedianFocus(float[] distances,int count){
            if(count==0)return 8000;
            Array.Sort(distances,0,count);
            return (distances[(count-1)/2]+distances[count/2])*.5f;
        }
        private static float FrameTime(float dt){return Finite(dt)?Math.Max(0,Math.Min(.1f,dt)):0;}
        private sealed class FocusLens {
            internal float Distance=8000,Fstop=32,Amount,Radius;
            internal FocusSample Sample;
            private float target=8000,refresh,weight,farHold;
            private bool hasDistance;
            internal void Reset(){Distance=target=8000;Fstop=32;refresh=weight=farHold=Amount=Radius=0;hasDistance=false;Sample=default(FocusSample);}
            private static float Smooth(float t){
                t=Math.Max(0,Math.Min(1,t));
                return t*t*(3-2*t);
            }
            private static readonly float[] ApertureDistances={100,180,250,350,480};
            private static readonly float[] WideOpen={.52f,.45f,.40f,.36f,.32f};
            internal static float Aperture(float distance,float strength){
                float power=(strength-.1f)/.9f;
                float near=strength<=.65f
                    ?1.6f-.70f*(strength-.1f)/.55f
                    :.90f-(strength-.65f);
                float full=WideOpen[0];
                for(int i=1;i<ApertureDistances.Length;i++){
                    float start=ApertureDistances[i-1],end=ApertureDistances[i];
                    full+=(WideOpen[i]-WideOpen[i-1])*Smooth((distance-start)/(end-start));
                }
                // Gently widen depth-of-field slice at 35..85 cm so close subjects stay tack-sharp while background bokeh remains clearly visible.
                float closeGuard=0.55f*(1f-Smooth((distance-35f)/50f));
                return near+(full-WideOpen[0])*power+closeGuard;
            }
            internal static float SelfBodyClearFactor(float pitch){
                // Smoothly fade DoF out when looking down at the player's own torso/arms/legs (-30°..-52°).
                return 1f-Smooth((-pitch-30f)/22f);
            }
            internal static float NearClearFactor(float distance){
                // Only clear DoF when literally nose-on-wall/clipping (<=18..32 cm); >=32 cm keeps full active bokeh.
                return Smooth((distance-18f)/14f);
            }
            internal bool Step(bool observing,float dt,float strength,float pitch,Func<float> measure){
                dt=FrameTime(dt);
                if(observing){
                    refresh-=dt;
                    if(refresh<=0){
                        refresh=1f/18;
                        float measured=measure();
                        bool valid=Finite(measured);
                        float next=valid?Math.Max(35,measured):8000;
                        if(!hasDistance&&valid){
                            Distance=target=next;
                            hasDistance=true;
                            farHold=0;
                        }else if(next>=2500f&&target<1200f){
                            farHold+=1f/18f;
                            if(farHold>=0.12f){target=next;farHold=0;}
                        }else{
                            farHold=0;
                            if(Math.Abs(next-target)>Math.Max(12,target*.02f))target=next;
                        }
                    }
                    Distance+=(target-Distance)*(1-(float)Math.Exp(-dt/(target>Distance?.24f:.12f)));
                }else refresh=0;
                weight+=((observing?1:0)-weight)*(1-(float)Math.Exp(-dt/(observing?.12f:.09f)));
                float opticalWeight=weight*SelfBodyClearFactor(pitch)*NearClearFactor(Distance)*(1-Smooth((Distance-550)/400));
                // CoC scales with the reciprocal of f-stop. DepthBlur would also blur the focal plane.
                Fstop=opticalWeight>.0001f?Aperture(Distance,strength)/opticalWeight:0;
                Amount=.45f; // Positive denominator in the renderer; Radius=0 disables DepthBlur.
                Radius=0;
                return observing||weight>.05f;
            }
        }
    }
}
