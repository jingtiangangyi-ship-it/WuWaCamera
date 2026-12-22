using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.CompilerServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;

namespace WuWaCamera {
    // Shared source in all three helpers. Cache only against the actual loaded assemblies.
    public static class ManagedCompatibility {
        private const string Core = "f2c9e329-0f5e-4676-9aa1-d7c93bbdb1d1";
        private const string Engine = "b206537a-e024-4dc9-a119-e03902eeb7c5";
        private const string Update38Game = "793dfd03-0f45-4cd2-8afc-a8fedff89320";
        private const string Hotfix3810Game = "7c365930-9ddb-4434-81d0-61403b9ec299";
        private const string Hotfix1118Game = "8f46bfc5-2324-43f2-ba98-470982097176";
        private const string Hotfix1121Game = "e0dfb80a-b54e-4ff9-80fc-cd56289f7fcb";
#if WUWA_HUD_CONTRACT
        private const string Capability = "HUD";
        private const string BaselineId = "8146c2ee7f5edbe85712110e598a6aec23c1e46cf1d7eb5aa7f0dee9448b0122";
        private const string Scope = "HUD";
#else
#if WUWA_FACING_CONTRACT
        private const string Capability = "FACING";
#else
        private const string Capability = "VIEW";
#endif
        private const string BaselineId = "76166bec6f2f5d25d0df34e6057ecc8e52bf1381e3e8c54757f636b777fb8a76";
        private const string Scope = "CAMERA";
#endif
        private static readonly string CacheKey = "WuWaCamera.GameContract.8." + Capability + "." + BaselineId;
        private static readonly object Sync = string.Intern(CacheKey);
        private static Assembly cachedGame, cachedCore, cachedEngine;
        private static volatile Assembly[] boundAssemblies;
        private static volatile string bindingError;
        private static string cachedError, mode = "UNVERIFIED";
        private static readonly object PollSync = new object();
        private static bool started;
        private static int diagnosticStarted;
        private static volatile string progress = "WAIT";
        private static bool baseline38Started;
        private static volatile string baseline38Progress = "WAIT";
        public static string Mode { get { return mode; } }
        public static string BindAssemblies(object gameObject,object coreObject,object engineObject) {
            lock(Sync) {
                if(bindingError!=null)return bindingError;
                Assembly game=gameObject as Assembly,core=coreObject as Assembly,engine=engineObject as Assembly;
                if(game==null||core==null||engine==null)return "COMPAT_ASSEMBLIES_NOT_READY";
                if(boundAssemblies!=null) {
                    if(boundAssemblies[0]==game&&boundAssemblies[1]==core&&boundAssemblies[2]==engine)return "PASS";
                    bindingError="COMPAT_ASSEMBLY_SET_CHANGED";return bindingError;
                }
                if(game.GetName().Name!="Aki.Game"||core.GetName().Name!="Aki.Core"||engine.GetName().Name!="UnrealEngine")return "COMPAT_ASSEMBLY_BINDING_IDENTITY";
                boundAssemblies=new Assembly[]{game,core,engine};return "PASS";
            }
        }
        internal static Assembly[] Assemblies {
            get {
                Assembly[] value=boundAssemblies;
                if(bindingError!=null)throw new InvalidOperationException(bindingError);
                if(value==null)throw new InvalidOperationException("COMPAT_ASSEMBLIES_NOT_BOUND");
                return value;
            }
        }
        public static string CheckCapability(string capability) {
            return mode=="AUTO_VERIFIED_CAPABILITIES_38"?CapabilityCompatibility.Check(capability):"PASS";
        }
        private static bool KnownGame(Guid id) {
            return id == new Guid("922c200e-a354-49f9-b9bb-22311e0e36fc") || id == new Guid("398499d1-a649-4e50-8ac2-270d7cbbc858") || id == new Guid("630e3143-f5eb-42e7-940c-5f1af45f3fb6") || id == new Guid(Update38Game) || id == new Guid(Hotfix3810Game) || id == new Guid(Hotfix1118Game) || id == new Guid(Hotfix1121Game);
        }
        private static bool Matches38Family(Guid game, Guid core, Guid engine) {
            // Version identifiers select the legacy path; 3.8 admission is proved by actual capabilities.
            if (game == new Guid("922c200e-a354-49f9-b9bb-22311e0e36fc") || game == new Guid("398499d1-a649-4e50-8ac2-270d7cbbc858") || game == new Guid("630e3143-f5eb-42e7-940c-5f1af45f3fb6")) return false;
            if (core == new Guid(Core) || engine == new Guid(Engine)) return false;
            return game != Guid.Empty && core != Guid.Empty && engine != Guid.Empty;
        }
        private static void RecordRuntimeReader(Assembly game) {
            if (!string.Equals(Scope, "HUD", StringComparison.Ordinal)) return;
            if (game.ManifestModule.ModuleVersionId != new Guid("630e3143-f5eb-42e7-940c-5f1af45f3fb6") || Interlocked.Exchange(ref diagnosticStarted, 1) != 0) return;
            // Capture only the remaining UI shape discrepancy; do not rescan known profiles at startup.
            ThreadPool.QueueUserWorkItem(delegate {
                try {
                    List<string> lines = new List<string>();
                    lines.Add("GAME=" + game.ManifestModule.ModuleVersionId + ";RUNTIME=" + Environment.Version + ";SCOPE=" + Scope);
                    using (Stream resource = typeof(ManagedCompatibility).Assembly.GetManifestResourceStream("WuWaCamera.GameContracts.txt"))
                    using (StreamReader reader = new StreamReader(resource, Encoding.UTF8)) {
                        reader.ReadLine();
                        string members = reader.ReadLine();
                        RuntimeContract.SetMembers(members.Substring(8).Split(','));
                    }
                    lines.AddRange(RuntimeContract.Records(game.GetType("AkiClient.Game.Aki.Data.Fight.UI.SSpecialEnergyBarKey", true), false));
                    string text = string.Join("\n", lines.ToArray());
                    if (text.Length > 65536) throw new InvalidOperationException("COMPAT_DIAGNOSTIC_BUDGET");
                    File.WriteAllText(Path.Combine(Path.GetDirectoryName(typeof(ManagedCompatibility).Assembly.Location), "compat-runtime-reader.txt"), text, Encoding.UTF8);
                } catch (Exception) { /* Diagnostic failure never changes the verified profile. */ }
            });
        }
        public static string Poll() {
            lock (PollSync) {
                if (!started) {
                    started = true;
                    ThreadPool.QueueUserWorkItem(delegate {
                        try { Verify(); progress = "PASS"; }
                        catch (Exception e) { progress = e.ToString(); }
                    });
                }
                return progress;
            }
        }
        public static string PollBaseline38() {
            lock (PollSync) {
                if (!baseline38Started) {
                    baseline38Started = true;
                    ThreadPool.QueueUserWorkItem(delegate {
                        try {
                            Verify();
                            lock (Sync) {
                                if (!Matches38Family(cachedGame.ManifestModule.ModuleVersionId,
                                    cachedCore.ManifestModule.ModuleVersionId, cachedEngine.ManifestModule.ModuleVersionId))
                                    throw new InvalidOperationException("COMPAT_NOT_38_FAMILY");
                                if(mode!="AUTO_VERIFIED_CAPABILITIES_38")throw new InvalidOperationException("COMPAT_NOT_CAPABILITY_PROFILE");
                            }
                            baseline38Progress = "PASS";
                        } catch (Exception e) { baseline38Progress = e.ToString(); }
                    });
                }
                return baseline38Progress;
            }
        }
        public static void Verify() {
            Assembly game = null, core = null, engine = null;
            foreach (Assembly a in Assemblies) {
                string name = a.GetName().Name;
                if (name == "Aki.Game") { if (game != null && game != a) throw new InvalidOperationException("DUPLICATE_GAME_ASSEMBLY"); game = a; }
                if (name == "Aki.Core") { if (core != null && core != a) throw new InvalidOperationException("DUPLICATE_CORE_ASSEMBLY"); core = a; }
                if (name == "UnrealEngine") { if (engine != null && engine != a) throw new InvalidOperationException("DUPLICATE_ENGINE_ASSEMBLY"); engine = a; }
            }
            if (game == null || core == null || engine == null) throw new InvalidOperationException("COMPAT_ASSEMBLIES_NOT_READY");
            lock (Sync) {
                if (game == cachedGame && core == cachedCore && engine == cachedEngine) {
                    if (cachedError != null) throw new InvalidOperationException(cachedError);
                    return;
                }
                Guid id = game.ManifestModule.ModuleVersionId;
                Guid coreId = core.ManifestModule.ModuleVersionId;
                Guid engineId = engine.ManifestModule.ModuleVersionId;
                bool update38Game = id == new Guid(Update38Game) || id == new Guid(Hotfix3810Game) || id == new Guid(Hotfix1118Game) || id == new Guid(Hotfix1121Game);
                bool update38Profile = Matches38Family(id, coreId, engineId);
                bool legacyProfile = coreId == new Guid(Core) && engineId == new Guid(Engine);
                if (update38Profile) {
                    CapabilityCompatibility.Require(Capability);
                    cachedGame=game;cachedCore=core;cachedEngine=engine;cachedError=null;
                    mode="AUTO_VERIFIED_CAPABILITIES_38";return;
                }
                // Retain the reviewed pre-3.8 behavior; current builds use scoped capabilities above.
                if (!legacyProfile || (KnownGame(id) && update38Game))
                    throw new InvalidOperationException("COMPAT_CORE_ENGINE_CHANGED");
                string cacheKey = CacheKey;
                string autoMode = "AUTO_VERIFIED_GAME_CONTRACT";
                Assembly[] shared = AppDomain.CurrentDomain.GetData(cacheKey) as Assembly[];
                if (shared != null && shared.Length == 3 && shared[0] == game && shared[1] == core && shared[2] == engine) {
                    mode = KnownGame(id) ? "KNOWN_ASSEMBLY_PROFILE" : autoMode;
                    cachedGame = game; cachedCore = core; cachedEngine = engine; cachedError = null; return;
                }
                if (KnownGame(id)) {
                    mode = "KNOWN_ASSEMBLY_PROFILE";
                    RecordRuntimeReader(game);
                } else {
                    string resourceName = "WuWaCamera.GameContracts.txt";
                    using (Stream resource = typeof(ManagedCompatibility).Assembly.GetManifestResourceStream(resourceName)) {
                        if (resource == null) throw new InvalidOperationException("COMPAT_BASELINE_MISSING");
                        using (StreamReader reader = new StreamReader(resource, Encoding.UTF8)) {
                            string error = VerifySnapshot(game, reader);
                            if (error != null) {
                                cachedGame = game; cachedCore = core; cachedEngine = engine; cachedError = error; mode = "CONTRACT_CHANGED";
                                throw new InvalidOperationException(error);
                            }
                        }
                    }
                    mode = autoMode;
                }
                cachedGame = game; cachedCore = core; cachedEngine = engine; cachedError = null;
                AppDomain.CurrentDomain.SetData(cacheKey, new Assembly[] { game, core, engine });
            }
        }
        public static string VerifySnapshot(Assembly assembly, TextReader baseline) {
            string format = baseline.ReadLine();
            bool detailed = format == "WUWA_GAME_CONTRACT_4";
            if (!detailed && format != "WUWA_GAME_CONTRACT_3") return "COMPAT_BASELINE_FORMAT";
            string members = baseline.ReadLine();
            if (members == null || !members.StartsWith("MEMBERS\t", StringComparison.Ordinal)) return "COMPAT_BASELINE_FORMAT";
            RuntimeContract.SetMembers(members.Substring(8).Split(','));
            string line = baseline.ReadLine(); int count = 0;
            while (line != null) {
                int tab = line.IndexOf('\t');
                if (tab <= 0) return "COMPAT_BASELINE_FORMAT";
                string name = line.Substring(0, tab), expected = line.Substring(tab + 1);
                if (!expected.StartsWith("F:", StringComparison.Ordinal) && !expected.StartsWith("S:", StringComparison.Ordinal)) return "COMPAT_BASELINE_FORMAT";
                Type type = assembly.GetType(name.Replace('/', '+'), false);
                if (type == null) return "COMPAT_TYPE_MISSING:" + name;
                string actual; string[] records;
                try { records = detailed ? RuntimeContract.Records38(type, expected[0] == 'F') : RuntimeContract.Records(type, expected[0] == 'F'); actual = RuntimeContract.Hash(string.Join("\n", records)); }
                catch (Exception e) { return "COMPAT_READ_FAILED:" + name + ":" + e.GetType().Name; }
                Dictionary<string,string> expectedMembers = new Dictionary<string,string>(StringComparer.Ordinal);
                line = baseline.ReadLine();
                while (detailed && line != null && line.StartsWith("\t", StringComparison.Ordinal)) {
                    string[] entry = line.Substring(1).Split('\t');
                    if (entry.Length != 2 || entry[0].Length == 0 || expectedMembers.ContainsKey(entry[0])) return "COMPAT_BASELINE_FORMAT";
                    expectedMembers.Add(entry[0],entry[1]); line = baseline.ReadLine();
                }
                if (detailed && expectedMembers.Count == 0) return "COMPAT_BASELINE_FORMAT";
                if (actual != expected.Substring(2)) {
                    if (detailed) {
                        Dictionary<string,string> actualMembers = new Dictionary<string,string>(StringComparer.Ordinal);
                        foreach (string record in records) actualMembers.Add(RuntimeContract.RecordKey(record),RuntimeContract.Hash(record));
                        foreach (KeyValuePair<string,string> entry in expectedMembers) {
                            string digest;
                            if (!actualMembers.TryGetValue(entry.Key,out digest)) return "COMPAT_MEMBER_MISSING:" + name + ":" + entry.Key;
                            if (digest != entry.Value) return "COMPAT_MEMBER_CHANGED:" + name + ":" + entry.Key;
                        }
                        foreach (string key in actualMembers.Keys)
                            if (!expectedMembers.ContainsKey(key)) return "COMPAT_MEMBER_ADDED:" + name + ":" + key;
                    }
                    return "COMPAT_TYPE_CHANGED:" + name;
                }
                count++;
            }
            return count == 0 ? "COMPAT_BASELINE_EMPTY" : null;
        }
    }

    public static class RuntimeContract {
        private const BindingFlags All = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly;
        private static readonly Dictionary<short, OpCode> Codes = CreateCodes();
        private static Dictionary<string, bool> reflectedMembers = new Dictionary<string, bool>(StringComparer.Ordinal);
        public static void SetMembers(string[] names) {
            reflectedMembers = new Dictionary<string, bool>(StringComparer.Ordinal);
            foreach(string name in names)reflectedMembers[name]=true;
        }
        private static bool Uses(MethodBase method) {
            string name = method.Name;
            return reflectedMembers.ContainsKey(name) || ((name.StartsWith("get_", StringComparison.Ordinal) || name.StartsWith("set_", StringComparison.Ordinal)) && reflectedMembers.ContainsKey(name.Substring(4)));
        }
        private static Dictionary<short, OpCode> CreateCodes() {
            Dictionary<short, OpCode> result = new Dictionary<short, OpCode>();
            foreach (FieldInfo field in typeof(OpCodes).GetFields(BindingFlags.Public | BindingFlags.Static))
                if (field.FieldType == typeof(OpCode)) { OpCode code = (OpCode)field.GetValue(null); result[code.Value] = code; }
            return result;
        }
        public static string Hash(string value) {
            using (SHA256 sha = SHA256.Create()) return BitConverter.ToString(sha.ComputeHash(Encoding.UTF8.GetBytes(value))).Replace("-", "");
        }
        public static string TypeName(Type type) {
            if (type == null) return "";
            if (type.IsGenericParameter) return (type.DeclaringMethod == null ? "!" : "!!") + type.GenericParameterPosition;
            if (type.IsByRef) return TypeName(type.GetElementType()) + "&";
            if (type.IsPointer) return TypeName(type.GetElementType()) + "*";
            if (type.IsArray) return TypeName(type.GetElementType()) + "[" + new string(',', type.GetArrayRank() - 1) + "]";
            string scope = type.Assembly.GetName().Name;
            bool framework = scope == "mscorlib" || scope == "netstandard" || scope == "System.Private.CoreLib" || scope.StartsWith("System.", StringComparison.Ordinal) || scope == "System" || scope == "Microsoft.CSharp";
            string name = (framework ? "" : scope + "::") + (type.IsGenericType ? type.GetGenericTypeDefinition().FullName : type.FullName).Replace('+', '/');
            if (!type.IsGenericType || type.IsGenericTypeDefinition) return name;
            List<string> args = new List<string>(); foreach (Type t in type.GetGenericArguments()) args.Add(TypeName(t));
            return name + "<" + string.Join(",", args.ToArray()) + ">";
        }
        private static MethodBase Definition(MethodBase method) {
            Type decl = method.DeclaringType;
            if (method is MethodInfo && ((MethodInfo)method).IsGenericMethod) method = ((MethodInfo)method).GetGenericMethodDefinition();
            if (decl != null && decl.IsGenericType && !decl.IsGenericTypeDefinition) {
                Type open = decl.GetGenericTypeDefinition();
                foreach (MethodBase candidate in Methods(open)) if (candidate.MetadataToken == method.MetadataToken) return candidate;
            }
            return method;
        }
        public static string MethodName(MethodBase method) {
            MethodBase def = Definition(method);
            List<string> args = new List<string>(); foreach (ParameterInfo p in def.GetParameters()) args.Add(TypeName(p.ParameterType));
            string result = TypeName(method.DeclaringType) + "::" + method.Name + "(" + string.Join(",", args.ToArray()) + ")->" + (def is MethodInfo ? TypeName(((MethodInfo)def).ReturnType) : "System.Void");
            if (method.IsGenericMethod) {
                args.Clear(); foreach (Type a in method.GetGenericArguments()) args.Add(TypeName(a));
                result += "<" + string.Join(",", args.ToArray()) + ">";
            }
            return result;
        }
        public static string FieldName(FieldInfo field) {
            if ((field.Attributes & FieldAttributes.HasFieldRVA) != 0 && field.DeclaringType.Name.StartsWith("<PrivateImplementationDetails>", StringComparison.Ordinal)) {
                int size = System.Runtime.InteropServices.Marshal.SizeOf(field.FieldType);
                if (size < 1 || size > 16777216) throw new InvalidOperationException("COMPAT_RVA_SIZE");
                byte[] data = new byte[size]; RuntimeHelpers.InitializeArray(data, field.FieldHandle);
                using (SHA256 sha = SHA256.Create()) return "RVA:" + BitConverter.ToString(sha.ComputeHash(data)).Replace("-", "");
            }
            FieldInfo def = field;
            if (field.DeclaringType.IsGenericType && !field.DeclaringType.IsGenericTypeDefinition)
                foreach (FieldInfo candidate in field.DeclaringType.GetGenericTypeDefinition().GetFields(All)) if (candidate.MetadataToken == field.MetadataToken) { def = candidate; break; }
            return TypeName(field.DeclaringType) + "::" + field.Name + ":" + TypeName(def.FieldType);
        }
        public static string Value(object value) {
            if (value == null) return "null";
            if (value is string) return "string:" + Convert.ToBase64String(Encoding.UTF8.GetBytes((string)value));
            if (value is IFormattable) return value.GetType().Name + ":" + ((IFormattable)value).ToString(null, CultureInfo.InvariantCulture);
            return value.GetType().Name + ":" + value;
        }
        private static List<MethodBase> Methods(Type type) {
            List<MethodBase> methods = new List<MethodBase>(); methods.AddRange(type.GetMethods(All)); methods.AddRange(type.GetConstructors(All));
            // Some runtimes omit the static constructor from GetConstructors.
            if (type.TypeInitializer != null && !methods.Contains(type.TypeInitializer)) methods.Add(type.TypeInitializer);
            return methods;
        }
        private static string Generics(Type[] parameters) {
            StringBuilder text = new StringBuilder();
            foreach (Type p in parameters) {
                if (!p.IsGenericParameter) continue;
                text.Append('|').Append(p.GenericParameterPosition).Append(':').Append((int)p.GenericParameterAttributes);
                List<string> constraints = new List<string>(); foreach (Type c in p.GetGenericParameterConstraints()) constraints.Add(TypeName(c)); constraints.Sort(StringComparer.Ordinal);
                text.Append(':').Append(string.Join(",", constraints.ToArray()));
            }
            return text.ToString();
        }
        private static string Modifiers(Type[] required, Type[] optional) {
            StringBuilder text = new StringBuilder();
            foreach (Type t in required) text.Append("|required:").Append(TypeName(t));
            foreach (Type t in optional) text.Append("|optional:").Append(TypeName(t));
            return text.ToString();
        }
        public static int ReturnAttributes(ParameterAttributes attributes) {
            // Mono synthesizes Retval for the return slot; CoreCLR does not. Its position
            // already identifies the return value. Preserve all other flags and modifiers.
            return (int)(attributes & ~ParameterAttributes.Retval);
        }
        public static string DigestType(Type type) { return DigestType(type, true); }
        public static string RecordKey(string record) {
            if (record.StartsWith("T|",StringComparison.Ordinal)) return "T";
            if (record.StartsWith("I|",StringComparison.Ordinal)) return "I:" + record.Substring(2);
            int start = record.IndexOf('|') + 1, end = record.IndexOf('|',start);
            if (start == 0 || end < 0 || (record[0] != 'M' && record[0] != 'F' && record[0] != 'P')) throw new InvalidOperationException("COMPAT_RECORD_FORMAT");
            string name = record.Substring(start,end-start);
            if (record.Substring(1,start-2) == "64") name = Encoding.UTF8.GetString(Convert.FromBase64String(name));
            return record[0] + ":" + name;
        }
        public static string[] Records38(Type type, bool includeBodies) {
            return Records38Core(type,includeBodies,false,null);
        }
        public static string[] CapabilityRecords(Type type, Dictionary<string,bool> bodies) {
            return Records38Core(type,false,true,bodies);
        }
        private static string[] Records38Core(Type type,bool includeBodies,bool capability,Dictionary<string,bool> bodies) {
            List<string> records = new List<string>(RecordsCore(type,includeBodies,true,capability,bodies));
            // Reflection consumers use property-to-accessor metadata as well as method bodies.
            foreach (PropertyInfo property in type.GetProperties(All)) {
                if (!includeBodies && !reflectedMembers.ContainsKey(property.Name)) continue;
                List<string> args = new List<string>();
                foreach (ParameterInfo parameter in property.GetIndexParameters()) args.Add(TypeName(parameter.ParameterType));
                MethodInfo getter = property.GetGetMethod(true), setter = property.GetSetMethod(true);
                string name = property.Name + "(" + string.Join(",",args.ToArray()) + ")->" + TypeName(property.PropertyType);
                records.Add("P64|" + Convert.ToBase64String(Encoding.UTF8.GetBytes(name))
                    + "|" + (int)property.Attributes + "|" + (getter == null ? "" : MethodName(getter)) + "|" + (setter == null ? "" : MethodName(setter))
                    + Modifiers(property.GetRequiredCustomModifiers(),property.GetOptionalCustomModifiers()));
            }
            records.Sort(StringComparer.Ordinal); return records.ToArray();
        }
        public static string DigestType(Type type, bool includeBodies) {
            return Hash(string.Join("\n", Records(type, includeBodies)));
        }
        public static string[] Records(Type type, bool includeBodies) {
            return RecordsCore(type,includeBodies,false);
        }
        private static string[] RecordsCore(Type type, bool includeBodies, bool encodeNames,bool capability=false,Dictionary<string,bool> bodies=null) {
            List<string> records = new List<string>();
            System.Runtime.InteropServices.StructLayoutAttribute layout = type.StructLayoutAttribute;
            records.Add("T|" + (int)type.Attributes + "|" + TypeName(type.BaseType) + "|" + (layout == null ? 0 : layout.Pack) + "|" + (layout == null ? 0 : layout.Size) + Generics(type.IsGenericType ? type.GetGenericArguments() : Type.EmptyTypes));
            // Include inherited interfaces too; the build-side reader uses the same closure.
            foreach (Type face in type.GetInterfaces()) records.Add("I|" + TypeName(face));
            foreach (FieldInfo field in type.GetFields(All)) {
                if(capability&&!type.IsValueType&&!reflectedMembers.ContainsKey(field.Name))continue;
                int offset = -1;
                // Runtime-synthesized offsets on static fields are not instance layout.
                if (!field.IsStatic)
                    foreach (object a in field.GetCustomAttributes(typeof(System.Runtime.InteropServices.FieldOffsetAttribute), false)) offset = ((System.Runtime.InteropServices.FieldOffsetAttribute)a).Value;
                records.Add((encodeNames ? "F64|" + Convert.ToBase64String(Encoding.UTF8.GetBytes(field.Name)) : "F|" + field.Name) + "|" + TypeName(field.FieldType) + "|" + (int)field.Attributes + "|" + offset + "|" + (field.IsLiteral ? Value(field.GetRawConstantValue()) : "NO_CONSTANT") + Modifiers(field.GetRequiredCustomModifiers(), field.GetOptionalCustomModifiers()));
            }
            foreach (MethodBase method in Methods(type)) {
                if (!includeBodies && !Uses(method)) continue;
                // Generated local-function names contain '|'; 3.8 keys encode names without changing legacy records.
                StringBuilder record = new StringBuilder(encodeNames ? "M64|" : "M|");
                string methodName = MethodName(method);
                record.Append(encodeNames ? Convert.ToBase64String(Encoding.UTF8.GetBytes(methodName)) : methodName).Append('|').Append((int)method.Attributes).Append('|').Append((int)method.GetMethodImplementationFlags()).Append('|').Append((int)method.CallingConvention);
                foreach (ParameterInfo p in method.GetParameters()) record.Append("|P:").Append((int)p.Attributes).Append(':').Append((p.Attributes & ParameterAttributes.HasDefault) != 0 ? Value(p.RawDefaultValue) : "NO_CONSTANT").Append(Modifiers(p.GetRequiredCustomModifiers(), p.GetOptionalCustomModifiers()));
                MethodInfo mi = method as MethodInfo;
                if (mi != null) record.Append("|R:").Append(ReturnAttributes(mi.ReturnParameter.Attributes)).Append(Modifiers(mi.ReturnParameter.GetRequiredCustomModifiers(), mi.ReturnParameter.GetOptionalCustomModifiers()));
                if ((method.Attributes & MethodAttributes.PinvokeImpl) != 0) {
                    System.Runtime.InteropServices.DllImportAttribute import = (System.Runtime.InteropServices.DllImportAttribute)Attribute.GetCustomAttribute(method, typeof(System.Runtime.InteropServices.DllImportAttribute));
                    if (import == null) throw new InvalidOperationException("COMPAT_PINVOKE_UNREADABLE");
                    record.Append("|DLL:").Append(import.Value).Append(':').Append(import.EntryPoint).Append(':').Append((int)import.CallingConvention).Append(':').Append((int)import.CharSet).Append(':').Append(import.ExactSpelling).Append(':').Append(import.SetLastError).Append(':').Append(import.PreserveSig).Append(':').Append(import.BestFitMapping).Append(':').Append(import.ThrowOnUnmappableChar);
                }
                record.Append(Generics(method.IsGenericMethod ? method.GetGenericArguments() : Type.EmptyTypes));
                bool body=!capability||bodies.ContainsKey(method.Name)||method.Name.StartsWith("set_",StringComparison.Ordinal);
                record.Append("|B:").Append(body?Body(method):"CAPABILITY_SIGNATURE");
                records.Add(record.ToString());
            }
            records.Sort(StringComparer.Ordinal); return records.ToArray();
        }
        private sealed class Instruction { public int Offset, End; public OpCode Code; public object Operand; }
        private static string Body(MethodBase method) {
            MethodBody body = method.GetMethodBody(); if (body == null) return "NO_BODY";
            byte[] bytes = body.GetILAsByteArray(); List<Instruction> instructions = new List<Instruction>(); Dictionary<int, int> offsets = new Dictionary<int, int>();
            int p = 0;
            while (p < bytes.Length) {
                Instruction item = new Instruction(); item.Offset = p;
                short code = bytes[p++]; if (code == 0xfe) code = (short)(0xfe00 | bytes[p++]); item.Code = Codes[code];
                switch (item.Code.OperandType) {
                    case OperandType.InlineNone: break;
                    case OperandType.ShortInlineI: item.Operand = (sbyte)bytes[p++]; break;
                    case OperandType.ShortInlineVar: item.Operand = (int)bytes[p++]; break;
                    case OperandType.InlineVar: item.Operand = (int)BitConverter.ToUInt16(bytes, p); p += 2; break;
                    case OperandType.ShortInlineBrTarget: item.Operand = (int)(sbyte)bytes[p++]; break;
                    case OperandType.InlineI: case OperandType.InlineBrTarget: item.Operand = BitConverter.ToInt32(bytes, p); p += 4; break;
                    case OperandType.InlineI8: item.Operand = BitConverter.ToInt64(bytes, p); p += 8; break;
                    case OperandType.ShortInlineR: item.Operand = BitConverter.ToSingle(bytes, p); p += 4; break;
                    case OperandType.InlineR: item.Operand = BitConverter.ToDouble(bytes, p); p += 8; break;
                    case OperandType.InlineSwitch:
                        int count = BitConverter.ToInt32(bytes, p); p += 4; int[] targets = new int[count];
                        for (int i = 0; i < count; i++) { targets[i] = BitConverter.ToInt32(bytes, p); p += 4; } item.Operand = targets; break;
                    default:
                        int token = BitConverter.ToInt32(bytes, p); p += 4;
                        Type[] tc = method.DeclaringType.IsGenericType ? method.DeclaringType.GetGenericArguments() : null;
                        Type[] mc = method.IsGenericMethod ? method.GetGenericArguments() : null;
                        if (item.Code.OperandType == OperandType.InlineString) item.Operand = "S:" + Value(method.Module.ResolveString(token));
                        else if (item.Code.OperandType == OperandType.InlineSig) throw new InvalidOperationException("COMPAT_INLINE_SIG_UNSUPPORTED");
                        else {
                            MemberInfo member = method.Module.ResolveMember(token, tc, mc);
                            if (member is Type) item.Operand = "T:" + TypeName((Type)member);
                            else if (member is MethodBase) item.Operand = "M:" + MethodName((MethodBase)member);
                            else if (member is FieldInfo) item.Operand = "F:" + FieldName((FieldInfo)member);
                            else throw new InvalidOperationException("COMPAT_TOKEN_UNSUPPORTED");
                        }
                        break;
                }
                item.End = p; offsets.Add(item.Offset, instructions.Count); instructions.Add(item);
            }
            offsets.Add(bytes.Length, instructions.Count);
            StringBuilder text = new StringBuilder(); text.Append(body.InitLocals).Append('|').Append(body.MaxStackSize);
            foreach (LocalVariableInfo local in body.LocalVariables) text.Append("|L:").Append(TypeName(local.LocalType)).Append(':').Append(local.IsPinned);
            foreach (Instruction item in instructions) {
                text.Append('|').Append(item.Code.Value).Append(':');
                OperandType op = item.Code.OperandType;
                if (op == OperandType.InlineBrTarget || op == OperandType.ShortInlineBrTarget) text.Append("B:").Append(offsets[item.End + (int)item.Operand]);
                else if (op == OperandType.InlineSwitch) { foreach (int target in (int[])item.Operand) text.Append(offsets[item.End + target]).Append(','); }
                else if (op == OperandType.InlineMethod || op == OperandType.InlineField || op == OperandType.InlineType || op == OperandType.InlineTok || op == OperandType.InlineString) text.Append(item.Operand);
                else if (op == OperandType.ShortInlineVar || op == OperandType.InlineVar) text.Append("V:").Append(item.Operand);
                else text.Append(Value(item.Operand));
            }
            foreach (ExceptionHandlingClause clause in body.ExceptionHandlingClauses) {
                text.Append("|E:").Append((int)clause.Flags).Append(':').Append(offsets[clause.TryOffset]).Append(',').Append(offsets[clause.TryOffset + clause.TryLength]).Append(',').Append(offsets[clause.HandlerOffset]).Append(',').Append(offsets[clause.HandlerOffset + clause.HandlerLength]);
                text.Append(',').Append(clause.Flags == ExceptionHandlingClauseOptions.Filter ? offsets[clause.FilterOffset] : -1).Append(',').Append(clause.Flags == ExceptionHandlingClauseOptions.Clause ? TypeName(clause.CatchType) : "");
            }
            return Hash(text.ToString());
        }
    }
}
