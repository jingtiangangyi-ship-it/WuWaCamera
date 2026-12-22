using System;
using System.Collections.Generic;
using System.Reflection;
using System.Runtime.InteropServices;

namespace WuWaCamera {
    // Optional traversal bindings are deliberately separate from the required camera contract.
    internal static class TraversalCameraSignals {
        internal const int SoarBoost=1, SoarSpline=2, MotorDrifting=4, MotorBoost=8, MotorBraking=16,
            VehicleVelocity=32, VehicleYaw=64, SoarVertical=128, CameraFollowOnly=256;
        internal struct Sample {
            internal int VehicleType, MotorSubState, Flags, SoarUpDown;
            internal float Speed, Yaw, TurnRate, SoarTurn, Vx, Vy, Vz;
            internal bool HasVector;
        }
        [ThreadStatic] private static Dictionary<Type,Dictionary<string,MemberInfo>> bindings;
        [ThreadStatic] private static Dictionary<Assembly,Type> glideTypes;
        private const BindingFlags Instance=BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic|BindingFlags.DeclaredOnly;

        private static MemberInfo Bind(Type type,string key,bool component) {
            if(bindings==null)bindings=new Dictionary<Type,Dictionary<string,MemberInfo>>();
            Dictionary<string,MemberInfo> members;
            if(!bindings.TryGetValue(type,out members)){
                members=new Dictionary<string,MemberInfo>();bindings.Add(type,members);
            }
            MemberInfo result;
            if(members.TryGetValue(key,out result))return result;
            try {
                for(Type t=type;t!=null&&result==null;t=t.BaseType){
                    if(component)result=t.GetMethod(key,Instance,null,new Type[]{typeof(Type)},null);
                    else {
                        result=t.GetField(key,Instance);
                        if(result==null)result=t.GetProperty(key,Instance);
                    }
                }
            }catch{result=null;}
            members.Add(key,result);return result;
        }
        private static object Read(object target,string key) {
            if(target==null)return null;
            try{
                MemberInfo member=Bind(target.GetType(),key,false);
                FieldInfo field=member as FieldInfo;
                if(field!=null)return field.GetValue(target);
                PropertyInfo property=member as PropertyInfo;
                return property==null?null:property.GetValue(target,null);
            }catch{return null;}
        }
        private static int Integer(object target,string key,int fallback) {
            try{object value=Read(target,key);return value==null?fallback:Convert.ToInt32(value);}
            catch{return fallback;}
        }
        private static bool Number(object target,string key,out float number) {
            number=0;
            try{
                object value=Read(target,key);if(value==null)return false;
                float result=Convert.ToSingle(value);
                if(float.IsNaN(result)||float.IsInfinity(result))return false;
                number=result;return true;
            }catch{return false;}
        }
        // Keep the managed/native sample layout unchanged. Only the mech reads these high bits.
        internal const int MechWater=512, MechFocus=1024, MechPassage=2048, MechStunt=4096, MechFight=8192;
        internal static bool MechMotion(int position,int move) {
            return position==8||move==39||move==40||move==44||move==45;
        }
        [ThreadStatic] private static Type mechMove,mechPassage,mechStunt,mechPerform;
        [ThreadStatic] private static MethodInfo mechFocus;
        private static int MechFlags(object camera,object input) {
            object entity=Read(Read(camera,"CharacterEntityHandle"),"Entity")??Read(Read(input,"ActorComp"),"Entity");
            if(entity==null)return 0;
            MethodInfo get=Bind(entity.GetType(),"GetComponent",true) as MethodInfo;
            if(get==null)return 0;
            Assembly game=camera.GetType().Assembly;
            if(mechMove==null||mechMove.Assembly!=game){
                mechMove=game.GetType("MechaMoveComponent",false);
                mechPassage=game.GetType("MechaSplineMoveComponent",false);
                mechPerform=game.GetType("MechaPerformComponent",false);
                mechStunt=game.GetType("Aki.Game.NewWorld.Player.Component.MechaStuntSessionComponent",false);
                Type jet=game.GetType("CharacterJetFlightComponent",false);
                mechFocus=jet==null?null:jet.GetMethod("IsInFocusMode",Instance,null,Type.EmptyTypes,null);
            }
            if(mechMove==null)return 0;
            try{
                object move=get.Invoke(entity,new object[]{mechMove});
                if(move==null)return 0;
                int flags=Integer(move,"InWater",0)!=0?MechWater:0;
                object jet=Read(move,"JetFlightComp");
                if(mechFocus!=null&&mechFocus.DeclaringType.IsInstanceOfType(jet)&&true.Equals(mechFocus.Invoke(jet,null)))flags|=MechFocus;
                if(mechPassage!=null&&Integer(get.Invoke(entity,new object[]{mechPassage}),"InMechaAirPassage",0)!=0)flags|=MechPassage;
                if(mechStunt!=null&&Read(get.Invoke(entity,new object[]{mechStunt}),"CurrentSession")!=null)flags|=MechStunt;
                if(mechPerform!=null&&Integer(get.Invoke(entity,new object[]{mechPerform}),"CurMode",0)>1)flags|=MechFight;
                return flags;
            }catch(TargetInvocationException){return 0;}
        }
        private static object Glide(object camera,object input) {
            try{
                Assembly game=camera.GetType().Assembly;
                if(glideTypes==null)glideTypes=new Dictionary<Assembly,Type>();
                Type type;
                if(!glideTypes.TryGetValue(game,out type)){
                    type=game.GetType("CharacterGlideComponent",false);glideTypes.Add(game,type);
                }
                if(type==null)return null;
                object entity=Read(Read(camera,"CharacterEntityHandle"),"Entity")??Read(Read(input,"ActorComp"),"Entity");
                if(entity==null)return null;
                MethodInfo get=Bind(entity.GetType(),"GetComponent",true) as MethodInfo;
                return get==null?null:get.Invoke(entity,new object[]{type});
            }catch{return null;}
        }
        // ResolveStuntSkillId covers scripted dives and fly-throughs. Equipped free stunts can use other IDs.
        internal static bool StuntSkill(object skill) {
            if(skill==null)return false;
            switch(Integer(skill,"SkillId",0)){
                case 71014301: case 71014201: case 71014001: case 71014101: case 71014401: case 71014502:return true;
            }
            string name=Read(skill,"SkillName") as string;
            return name!=null&&(name.IndexOf("Stunt_",StringComparison.OrdinalIgnoreCase)>=0||name.Contains("特技"));
        }
        internal static Sample ReadSample(object camera,object input,int position,int move,int vehicleType=-1) {
            Sample result=new Sample();result.MotorSubState=-1;result.SoarUpDown=1;
            result.VehicleType=vehicleType<0?Integer(Read(camera,"CharacterDriveVehicleComponent"),"VehicleTypeInt",0):vehicleType;
            if(MechMotion(position,move))result.Flags|=MechFlags(camera,input);
            bool following=Integer(input,"InCameraFollowInput",0)!=0;
            if(following&&Integer(Read(camera,"CameraGuideController"),"ForceUsingCameraGuideParameters",-1)==0)
                result.Flags|=CameraFollowOnly;
            if(result.VehicleType==6){
                object actor=Read(camera,"VehicleActorComponent");
                object movement=Read(camera,"VehicleMoveComponent");
                object vehicleInput=Read(camera,"VehicleInputComponent");
                int subState=Integer(movement,"MotorSubState",-1);
                if(subState>=0&&subState<=5)result.MotorSubState=subState;
                if(Integer(movement,"DriftingState",0)!=0)result.Flags|=MotorDrifting;
                if(Integer(vehicleInput,"InSprint",0)!=0)result.Flags|=MotorBoost;
                if(Integer(movement,"FrontBrakingState",0)!=0||Integer(movement,"BackBrakingState",0)!=0||
                    Integer(vehicleInput,"InBackBraking",0)!=0)result.Flags|=MotorBraking;
                object velocity=Read(actor,"ActorVelocityProxy");
                if(Number(velocity,"X",out result.Vx)&&Number(velocity,"Y",out result.Vy)&&Number(velocity,"Z",out result.Vz)){
                    float speed=(float)Math.Sqrt((double)result.Vx*result.Vx+(double)result.Vy*result.Vy+(double)result.Vz*result.Vz);
                    if(!float.IsInfinity(speed)){result.Speed=speed;result.HasVector=true;result.Flags|=VehicleVelocity;}
                }
                if(!result.HasVector&&Number(movement,"Speed",out result.Speed)&&result.Speed>=0)result.Flags|=VehicleVelocity;
                if(Number(Read(actor,"ActorRotationProxy"),"Yaw",out result.Yaw))result.Flags|=VehicleYaw;
                float steering;
                if(Number(Read(actor,"InputDirectProxy"),"Y",out steering))
                    result.TurnRate=(float)Math.Max(-1.0,Math.Min(1.0,steering))*45;
                else Number(movement,"TurnRate",out result.TurnRate);
            }
            if((position==2&&move==28)||(result.VehicleType==6&&result.MotorSubState==5)){
                object glide=Glide(camera,input);
                if(Integer(glide,"SoarBoostOn",0)!=0)result.Flags|=SoarBoost;
                if(Integer(glide,"InSoarSplineMove",0)!=0)result.Flags|=SoarSpline;
                int upDown=Integer(glide,"SoarUpDownState",-1);
                if(upDown>=0&&upDown<=2){result.SoarUpDown=upDown;result.Flags|=SoarVertical;}
                Number(glide,"OffsetTurnAngle",out result.SoarTurn);
            }
            return result;
        }
    }

    // This assembly only reads existing managed objects. It installs no hooks.
    public static class FirstPersonActionSignals {
        [StructLayout(LayoutKind.Sequential, Pack=4)]
        public struct Sample {
            public int Status, Performance, PerformanceIndex, Skill, Position, Move, Direction, StateSkill, StateStand;
            public float Forward, Right, LookYaw, LookPitch;
            public int Errors;
            public int VehicleType, MotorSubState, DynamicFlags, SoarUpDown;
            public float VehicleSpeed, VehicleTurnRate, SoarTurnAngle;
        }
        private const BindingFlags Instance = BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly;
        private static FieldInfo activeCamera;
        private static Type boundCamera, boundRole;
        private static FieldInfo character, controller, input, pawnPointer, controllerPointer;
        private static FieldInfo state, movement, skill, animation, role;
        private static MethodInfo getMove, getLook, getPosition, getMoveState, getDirection, getSkill;
        private static MemberInfo moveX, moveY, lookX, lookY;
        private static PropertyInfo performance, performanceIndex, stateSkill, stateStand;
        private static int errors;
        private static bool faulted;

        private static FieldInfo Field(Type type, string name) {
            for(Type t=type;t!=null;t=t.BaseType){FieldInfo f=t.GetField(name,Instance);if(f!=null)return f;}
            throw new MissingFieldException(type.FullName,name);
        }
        private static PropertyInfo Property(Type type,string name) {
            for(Type t=type;t!=null;t=t.BaseType){PropertyInfo p=t.GetProperty(name,Instance);if(p!=null)return p;}
            throw new MissingMemberException(type.FullName,name);
        }
        private static MethodInfo Method(Type type,string name) {
            for(Type t=type;t!=null;t=t.BaseType){MethodInfo m=t.GetMethod(name,Instance,null,Type.EmptyTypes,null);if(m!=null)return m;}
            throw new MissingMethodException(type.FullName,name);
        }
        private static MemberInfo Axis(Type type,string name) {
            for(Type t=type;t!=null;t=t.BaseType){FieldInfo f=t.GetField(name,Instance);if(f!=null)return f;PropertyInfo p=t.GetProperty(name,Instance);if(p!=null)return p;}
            throw new MissingMemberException(type.FullName,name);
        }
        private static object Value(MemberInfo member,object target) {
            FieldInfo f=member as FieldInfo;return f!=null?f.GetValue(target):((PropertyInfo)member).GetValue(target,null);
        }
        private static float Number(MemberInfo member,object target) {
            float value=Convert.ToSingle(Value(member,target));
            if(float.IsNaN(value)||float.IsInfinity(value))throw new InvalidOperationException("Nonfinite action input");
            return value;
        }
        private static void Bind(Type type) {
            character=Field(type,"Character");controller=Field(type,"CharacterController");input=Field(type,"CharacterInputComponent");
            pawnPointer=Field(character.FieldType,"_NativePtr");controllerPointer=Field(controller.FieldType,"_NativePtr");
            Type inputs=input.FieldType;state=Field(inputs,"StateComp");movement=Field(inputs,"MoveComp");skill=Field(inputs,"SkillComponent");
            animation=Field(movement.FieldType,"AnimComp");role=Field(animation.FieldType,"MainAnimInstanceRole");
            getMove=Method(inputs,"GetMoveVectorCache");getLook=Method(inputs,"GetCameraInput");
            moveX=Axis(getMove.ReturnType,"X");moveY=Axis(getMove.ReturnType,"Y");lookX=Axis(getLook.ReturnType,"Item1");lookY=Axis(getLook.ReturnType,"Item2");
            getPosition=Method(state.FieldType,"get_PositionState");getMoveState=Method(state.FieldType,"get_MoveState");getDirection=Method(state.FieldType,"get_DirectionState");
            getSkill=Method(skill.FieldType,"get_CurrentSkill");boundCamera=type;boundRole=null;
        }
        public static Sample Poll(IntPtr expectedPawn,IntPtr expectedController) {
            Sample result=new Sample();result.Errors=errors;result.MotorSubState=-1;result.SoarUpDown=1;
            if(faulted){result.Status=-1;return result;}
            try {
                if(activeCamera==null){
                    activeCamera=AppDomain.CurrentDomain.GetData("WuWaCamera.ActiveCameraSource") as FieldInfo;
                    if(activeCamera==null)return result;
                }
                WeakReference reference=activeCamera.GetValue(null) as WeakReference;
                object camera=reference==null?null:reference.Target;if(camera==null)return result;
                if(boundCamera!=camera.GetType())Bind(camera.GetType());
                object pawn=character.GetValue(camera),owner=controller.GetValue(camera);
                if(pawn==null||owner==null||(IntPtr)pawnPointer.GetValue(pawn)!=expectedPawn||(IntPtr)controllerPointer.GetValue(owner)!=expectedController)return result;
                object inputs=input.GetValue(camera);if(inputs==null)return result;
                object states=state.GetValue(inputs),moves=movement.GetValue(inputs),skills=skill.GetValue(inputs);
                if(states==null||moves==null||skills==null)return result;
                result.Position=Convert.ToInt32(getPosition.Invoke(states,null));result.Move=Convert.ToInt32(getMoveState.Invoke(states,null));
                // The mech ABP need not expose a humanoid MainAnimInstanceRole.
                object activeSkill=getSkill.Invoke(skills,null);
                bool stunt=TraversalCameraSignals.StuntSkill(activeSkill);
                if(!stunt&&!TraversalCameraSignals.MechMotion(result.Position,result.Move)){
                    object anim=animation.GetValue(moves),instance=anim==null?null:role.GetValue(anim);if(instance==null)return result;
                    if(boundRole!=instance.GetType()){
                        performance=Property(instance.GetType(),"bPerformance");performanceIndex=Property(instance.GetType(),"PerformanceIndex");
                        stateSkill=Property(instance.GetType(),"bStateSkill");stateStand=Property(instance.GetType(),"bStateStand");
                        if(performance.PropertyType!=typeof(bool)||performanceIndex.PropertyType!=typeof(int)||stateSkill.PropertyType!=typeof(bool)||stateStand.PropertyType!=typeof(bool))throw new InvalidOperationException("Action property types changed");
                        boundRole=instance.GetType();
                    }
                    result.Performance=(bool)performance.GetValue(instance,null)?1:0;result.PerformanceIndex=(int)performanceIndex.GetValue(instance,null);
                    result.StateSkill=(bool)stateSkill.GetValue(instance,null)?1:0;result.StateStand=(bool)stateStand.GetValue(instance,null)?1:0;
                }
                result.Skill=activeSkill!=null?1:0;
                result.Direction=Convert.ToInt32(getDirection.Invoke(states,null));
                object axes=getMove.Invoke(inputs,null),look=getLook.Invoke(inputs,null);
                result.Forward=Number(moveX,axes);result.Right=Number(moveY,axes);result.LookYaw=Number(lookX,look);result.LookPitch=Number(lookY,look);
                TraversalCameraSignals.Sample traversal=TraversalCameraSignals.ReadSample(camera,inputs,result.Position,result.Move);
                result.VehicleType=traversal.VehicleType;result.MotorSubState=traversal.MotorSubState;
                result.DynamicFlags=traversal.Flags|(stunt?TraversalCameraSignals.MechStunt:0);result.SoarUpDown=traversal.SoarUpDown;
                result.VehicleSpeed=traversal.Speed;result.VehicleTurnRate=traversal.TurnRate;result.SoarTurnAngle=traversal.SoarTurn;
                result.Status=1;return result;
            }catch{faulted=true;result.Status=-1;result.Errors=++errors;return result;}
        }
    }
}
