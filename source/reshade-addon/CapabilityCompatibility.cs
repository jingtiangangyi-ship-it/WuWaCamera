using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Text;

namespace WuWaCamera {
    // Each helper has its own immutable manifest and cache, including optional capabilities.
    public static class CapabilityCompatibility {
        private static readonly object Sync=new object();
        private static readonly Dictionary<string,string> results=new Dictionary<string,string>(StringComparer.Ordinal);
        private static readonly List<string> bodyWarnings=new List<string>();
        // ABI digests of protected manifest rows, in manifest order, from the reviewed 3.8.13 assemblies.
        // Version 1 manifests contain a combined ABI/body digest for each individual row.
        private static readonly Dictionary<string,string> protectedAbi=new Dictionary<string,string>(StringComparer.Ordinal) {
            {"FACING","5B521044027C9335E5148C3A245FFA5308AB622ADF7FB13E107375F09557386B"},
            {"VIEW","F322AB4CB60E731E6D04F083D189211F886A101491F5AF6E743644AD271AA3F7"},
            {"SHOULDER","F6F06416EC2C93DABF230279E4434D580FE94FD204C8623B605D476C18CE9D50"},
            {"HUD","6161D80FD4D410638779DE71663FE517828620A892287A427512D6B30E1C0A12"}
        };
        private static Assembly[] bound;
        internal static string ProtectedMethodName(string key,Dictionary<string,bool> bodies) {
            if(!key.StartsWith("M:",StringComparison.Ordinal))return null;
            int arguments=key.IndexOf('(');
            if(arguments<4)return null;
            int ownerEnd=key.LastIndexOf("::",arguments,StringComparison.Ordinal);
            if(ownerEnd<2||ownerEnd+2>=arguments)return null;
            string name=key.Substring(ownerEnd+2,arguments-ownerEnd-2);
            return bodies.ContainsKey(name)||name.StartsWith("set_",StringComparison.Ordinal)?name:null;
        }
        internal static string MethodAbi(string record) {
            return record.Substring(0,record.LastIndexOf("|B:",StringComparison.Ordinal));
        }
        public static void Require(string capability) {
            string error=Check(capability);if(error!="PASS")throw new InvalidOperationException(error);
        }
        public static string Check(string capability) {
            lock(Sync) {
                Assembly[] assemblies=new Assembly[3];string[] names={"Aki.Game","Aki.Core","UnrealEngine"};
                foreach(Assembly assembly in ManagedCompatibility.Assemblies)for(int i=0;i<names.Length;i++) {
                    if(assembly.GetName().Name!=names[i])continue;
                    if(assemblies[i]!=null&&assemblies[i]!=assembly)return "CAPABILITY_DUPLICATE_ASSEMBLY:"+names[i];
                    assemblies[i]=assembly;
                }
                for(int i=0;i<assemblies.Length;i++)if(assemblies[i]==null)return "CAPABILITY_ASSEMBLIES_NOT_READY";
                if(bound!=null)for(int i=0;i<bound.Length;i++)if(bound[i]!=assemblies[i])return "CAPABILITY_ASSEMBLY_SET_CHANGED";
                bound=assemblies;
                string result;if(results.TryGetValue(capability,out result))return result;
                try {result=Verify(capability,assemblies);}
                catch(Exception e){result="CAPABILITY_READ_FAILED:"+capability+":"+e.GetType().Name+":"+e.Message;}
                results.Add(capability,result);return result;
            }
        }
        internal static string InputSpaceField = "IsLocalInputInternal";
        // Select a candidate schema by the input representation. The capability
        // manifest below still verifies the exact members, ABI and value layouts.
        private static string InputSchema(Type input) {
            if(input==null)return null;
            const BindingFlags fields=BindingFlags.Instance|BindingFlags.NonPublic|BindingFlags.Public|BindingFlags.DeclaredOnly;
            FieldInfo modern=input.GetField("InputDirectSpaceInternal",fields);
            FieldInfo legacy=input.GetField("IsLocalInputInternal",fields);
            if(modern==null)return legacy!=null&&legacy.FieldType==typeof(bool)?legacy.Name:null;
            Type space=modern.FieldType;
            if(legacy!=null||!space.IsEnum||space.FullName!="EInputDirectSpace"||space.Assembly!=input.Assembly)return null;
            FieldInfo relative=space.GetField("Relative",BindingFlags.Public|BindingFlags.Static);
            return relative!=null&&relative.IsLiteral&&Convert.ToInt64(relative.GetRawConstantValue())==1?modern.Name:null;
        }
        // CN 4.0 SetInputFacingFromInputDirect compares EInputDirectSpace.Relative (1).
        // World and World3D must not be grouped with Relative. Legacy true also converts to 1.
        internal static bool LocalInput(object value) { return Convert.ToInt32(value)==1; }
        private static string Verify(string capability,Assembly[] assemblies) {
            // HUD has its own contract and no dependency on locomotion fields.
            if(capability=="HUD") {
                string modern=VerifyManifest(capability,assemblies,true);
                if(modern=="PASS")return modern;
                return VerifyManifest(capability,assemblies,false)=="PASS"?"PASS":modern;
            }
            string schema=InputSchema(assemblies[0].GetType("CharacterInputComponent",false));
            if(schema==null)return "CAPABILITY_INPUT_SCHEMA_UNKNOWN:"+capability;
            string result=VerifyManifest(capability,assemblies,schema=="InputDirectSpaceInternal");
            if(result=="PASS")InputSpaceField=schema;
            return result;
        }
        private static string VerifyManifest(string capability,Assembly[] assemblies,bool cn40) {
            using(Stream stream=typeof(CapabilityCompatibility).Assembly.GetManifestResourceStream("WuWaCamera.Capability."+capability+(cn40?".40.txt":".txt"))) {
                if(stream==null)return "CAPABILITY_MANIFEST_MISSING:"+capability;
                using(StreamReader reader=new StreamReader(stream,Encoding.UTF8)) {
                    if(reader.ReadLine()!="WUWA_CAPABILITY_1")return "CAPABILITY_MANIFEST_FORMAT";
                    string members=reader.ReadLine(),protectedMethods=reader.ReadLine();
                    if(members==null||!members.StartsWith("MEMBERS\t",StringComparison.Ordinal)||protectedMethods==null||!protectedMethods.StartsWith("BODIES\t",StringComparison.Ordinal))return "CAPABILITY_MANIFEST_FORMAT";
                    RuntimeContract.SetMembers(members.Substring(8).Split(','));
                    Dictionary<string,bool> bodies=new Dictionary<string,bool>(StringComparer.Ordinal);
                    foreach(string name in protectedMethods.Substring(7).Split(','))bodies[name]=true;
                    List<string> abi=new List<string>(),warnings=new List<string>();
                    string line=reader.ReadLine();int types=0;
                    while(line!=null) {
                        string[] header=line.Split('\t');if(header.Length!=3)return "CAPABILITY_MANIFEST_FORMAT";
                        Assembly assembly=null;foreach(Assembly candidate in assemblies)if(candidate.GetName().Name==header[0])assembly=candidate;
                        if(assembly==null)return "CAPABILITY_ASSEMBLY_MISSING:"+header[0];
                        Type type=assembly.GetType(header[1].Replace('/','+'),false);
                        if(type==null)return "CAPABILITY_TYPE_MISSING:"+capability+":"+header[1];
                        Dictionary<string,string> actual=new Dictionary<string,string>(StringComparer.Ordinal);
                        int actualFields=type.GetFields(BindingFlags.Instance|BindingFlags.Public|BindingFlags.NonPublic|BindingFlags.DeclaredOnly).Length,expectedFields=0,records=0;
                        foreach(string record in RuntimeContract.CapabilityRecords(type,bodies)) {
                            string key=RuntimeContract.RecordKey(record);actual.Add(key,record);
                        }
                        line=reader.ReadLine();
                        while(line!=null&&line.StartsWith("\t",StringComparison.Ordinal)) {
                            string[] entry=line.Substring(1).Split('\t');if(entry.Length!=2)return "CAPABILITY_MANIFEST_FORMAT";
                            string record;if(!actual.TryGetValue(entry[0],out record))return "CAPABILITY_MEMBER_MISSING:"+capability+":"+header[1]+":"+entry[0];
                            bool protectedMethod=ProtectedMethodName(entry[0],bodies)!=null;
                            if(protectedMethod)abi.Add(MethodAbi(record));
                            if(RuntimeContract.Hash(record)!=entry[1]){
                                if(!protectedMethod)return "CAPABILITY_MEMBER_CHANGED:"+capability+":"+header[1]+":"+entry[0];
                                warnings.Add(capability+":"+header[1]+"."+entry[0]);
                            }
                            if(entry[0].StartsWith("F:",StringComparison.Ordinal)&&!type.GetField(entry[0].Substring(2),BindingFlags.Instance|BindingFlags.Static|BindingFlags.Public|BindingFlags.NonPublic|BindingFlags.DeclaredOnly).IsStatic)expectedFields++;
                            records++;line=reader.ReadLine();
                        }
                        if(records==0)return "CAPABILITY_MANIFEST_EMPTY_TYPE";
                        // Only instance fields affect layout; new enum literals/static fields may be unrelated.
                        if(header[2]=="V"&&actualFields!=expectedFields)return "CAPABILITY_LAYOUT_CHANGED:"+capability+":"+header[1];
                        types++;
                    }
                    if(warnings.Count!=0){
                        string expected;
                        if(!protectedAbi.TryGetValue(capability,out expected)||RuntimeContract.Hash(string.Join("\n",abi.ToArray()))!=expected)
                            return "CAPABILITY_MEMBER_CHANGED:"+warnings[0];
                        foreach(string warning in warnings)
                            if(bodyWarnings.Count<16&&!bodyWarnings.Contains(warning))bodyWarnings.Add(warning);
                    }
                    if(types==0)return "CAPABILITY_MANIFEST_EMPTY";
                    return "PASS";
                }
            }
        }
        public static string Report() {
            lock(Sync) {
                StringBuilder text=new StringBuilder();
                foreach(KeyValuePair<string,string> entry in results){if(text.Length>0)text.Append(';');text.Append(entry.Key).Append('=').Append(entry.Value);}
                if(bodyWarnings.Count>0){if(text.Length>0)text.Append(';');text.Append("BODY_DRIFT=").Append(bodyWarnings.Count);}
                return text.ToString();
            }
        }
        public static void Failed(string capability,Exception error) {
            lock(Sync){results[capability]="BINDING_FAILED:"+error.GetType().Name+":"+error.Message;}
        }
    }
}
