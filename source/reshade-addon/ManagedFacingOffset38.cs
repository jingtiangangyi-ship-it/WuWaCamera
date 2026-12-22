using System;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.CompilerServices;

namespace WuWaCamera {
    public static partial class ManagedFacing {
        private static Action<object,float,object> originalFacingOffset;
        private static object offsetInput,offsetActor,offsetMove,offsetState;
        private static IntPtr offsetPawn;
        private static bool offsetUnavailable;

        public static void SetOriginalFacingOffset(IntPtr trampoline) {
            Type[] args={typeof(object),typeof(float),typeof(object)};
            DynamicMethod method=new DynamicMethod("WuWaOriginalFacingOffset38",typeof(void),args,typeof(ManagedFacing),true);
            ILGenerator il=method.GetILGenerator();il.Emit(OpCodes.Ldarg_0);il.Emit(OpCodes.Ldarg_1);il.Emit(OpCodes.Ldarg_2);
            il.Emit(OpCodes.Ldc_I8,trampoline.ToInt64());il.Emit(OpCodes.Conv_I);
            il.EmitCalli(OpCodes.Calli,CallingConventions.Standard,typeof(void),args,null);il.Emit(OpCodes.Ret);
            originalFacingOffset=(Action<object,float,object>)method.CreateDelegate(typeof(Action<object,float,object>));
        }
        private static void RememberFacingOffsetOwner(object input,object actor,object movement,object state,IntPtr pawn) {
            offsetInput=input;offsetActor=actor;offsetMove=movement;offsetState=state;offsetPawn=pawn;
        }
        [MethodImpl(MethodImplOptions.NoInlining)]
        public static void FacingOffset(object movement,float delta,object result) {
            if(ReferenceEquals(movement,offsetMove))query(offsetPawn,-4,0,0,0,0);
            bool forcedTurn=false;
            if(!offsetUnavailable&&!faulted&&enabled&&ReferenceEquals(movement,offsetMove)){
                try {forcedTurn=Convert.ToSingle(Member(offsetActor,"OverrideTurnSpeed"))!=0;}
                catch {offsetUnavailable=true;observe(offsetPawn,3103,0);}
            }
            originalFacingOffset(movement,delta,result);
            if(forcedTurn||offsetUnavailable||faulted||!enabled||!ReferenceEquals(movement,offsetMove))return;
            try {
                observe(offsetPawn,3100,0);
                if(query(offsetPawn,-2,0,0,0,0)!=1||!ReferenceEquals(Read(offsetInput,"ActorComp"),offsetActor)||
                   !ReferenceEquals(Read(offsetInput,"MoveComp"),movement)||
                   (IntPtr)Read(Read(offsetActor,"ActorInternal"),"_NativePtr")!=offsetPawn||
                   CapabilityCompatibility.LocalInput(Read(offsetInput,CapabilityCompatibility.InputSpaceField))||(bool)Read(offsetInput,"InCameraFollowInput")||
                   (bool)Call(offsetInput,"IsActorRelativeMove")||(bool)Call(movement,"get_LockedRotation")||
                   (bool)Read(movement,"IsSpecialMove")||Convert.ToInt32(Call(offsetState,"get_PositionState"))!=0||
                   Call(Read(offsetInput,"SkillComponent"),"get_CurrentSkill")!=null){observe(offsetPawn,3102,0);return;}
                object animation=Read(movement,"AnimComp");
                int direction=Convert.ToInt32(Call(offsetState,"get_DirectionState"));
                if(direction==0||direction==1||Convert.ToSingle(Member(animation,"BattleIdleEndTime"))>0||(bool)Call(animation,"HasModelBuffer")){
                    observe(offsetPawn,3102,0);return;
                }
                int moveState=Convert.ToInt32(Call(offsetState,"get_MoveState"));
                if(moveState==7||(moveState!=6&&DateTime.UtcNow.Ticks<sprintStopGraceUntil)){observe(offsetPawn,3102,0);return;}
                if(!(bool)Member(movement,"IsJump")){
                    object shell=Member(animation,"ShellAnimInstance"),main=Member(animation,"MainAnimInstance");
                    if(shell!=null&&main!=null&&Call(shell,"GetCurrentActiveMontage")==null&&Call(main,"GetCurrentActiveMontage")==null)
                        query(offsetPawn,-3,moveState,0,0,0);
                }
                // 3.7 had no late AddMove facing delta. Keep the original evaluation, remove only its new output.
                Call(result,"Reset");observe(offsetPawn,3101,0);
            }catch{offsetUnavailable=true;observe(offsetPawn,3103,0);}
        }
    }
}
