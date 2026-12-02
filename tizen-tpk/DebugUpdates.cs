// Debug-only, API11/.NET6 bootstrap. Never compiled into release hosts.
#if NV_DEBUG_UPDATE_HOST && NV_API11
using System;
using System.IO;
using System.Text;
using System.Text.Json;
using System.Net;
using System.Net.Http;
using System.Reflection;
using System.Security.Cryptography;
using System.Threading;
using System.Threading.Tasks;
using System.Runtime.InteropServices;
namespace NuvioTpk {
    public sealed class DebugUpdates {
        public const string Contract="s90c-debug-lab-v1", Package="NuvioDbg01.NuvioPlusDebug";
        const int Limit=64*1024*1024;
        readonly string dir; readonly byte[] publicKey; readonly object gate=new object();
        readonly Func<byte[],IntPtr> loader; readonly Func<IntPtr,bool> router;
        readonly HttpClient http; State state; int busy,paused; long frames,lastFrameTicks,startedTicks;
        readonly Func<DateTime> clock;
        readonly Func<IntPtr,bool> probe;
        string status="disabled", error=""; bool restart, trial;
        [DllImport("libnuvio.so",EntryPoint="nv_tpk_debug_host_take")] static extern IntPtr nv_tpk_debug_host_take();
        [DllImport("libnuvio.so",EntryPoint="nv_tpk_debug_host_publish")] static extern void nv_tpk_debug_host_publish(string json);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] delegate int ContractProbe();
        [DllImport("libdl.so.2")] static extern IntPtr dlsym(IntPtr h,string symbol);
        public sealed class Core { public long sequence{get;set;} public string sha256{get;set;} public int size{get;set;} }
        public sealed class State {
            public int schema{get;set;}=1; public string server{get;set;} public long command{get;set;}
            public long highest{get;set;} public Core staged{get;set;} public Core selected{get;set;}
            public Core good{get;set;} public Core previous{get;set;} public Core pending{get;set;} public string failed{get;set;}
        }
        public DebugUpdates(string data,byte[] key,Func<byte[],IntPtr> load,Func<IntPtr,bool> route,HttpMessageHandler handler=null,Func<IntPtr,bool> checkContract=null,Func<DateTime> now=null) {
            clock=now??(()=>DateTime.UtcNow);lastFrameTicks=clock().Ticks;probe=checkContract??NativeContract;
            dir=Path.Combine(data,"perf-debug");Directory.CreateDirectory(dir); publicKey=key;loader=load;router=route;
            http=new HttpClient(handler??new HttpClientHandler{UseProxy=false,AllowAutoRedirect=false}){Timeout=TimeSpan.FromSeconds(20)};
            try{state=JsonSerializer.Deserialize<State>(File.ReadAllText(Path.Combine(dir,"state.json")));if(state==null||state.schema!=1)throw new Exception();}
            catch{state=new State();}
            // An unfinished native trial is rolled back before it can load again,
            // regardless of network/Mac availability. No app/account data is touched.
            if(state.pending!=null){state.failed=state.pending.sha256;state.selected=Fallback();state.pending=null;Save();status="recovered-after-incomplete-trial";}
        }
        public static byte[] EmbeddedKey() {using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("NuvioTpk.PerfDebugPublic.der")){if(s==null)throw new InvalidOperationException("debug-key-missing");using(var b=new MemoryStream()){s.CopyTo(b);return b.ToArray();}}}
        static bool NativeContract(IntPtr h){IntPtr p=dlsym(h,"nv_tpk_lab_contract");return p!=IntPtr.Zero&&Marshal.GetDelegateForFunctionPointer<ContractProbe>(p)()==1;}
        Core Fallback(){foreach(var c in new[]{state.good,state.previous})if(c!=null&&c.sha256!=state.failed&&ValidCore(c))return c;return null;}
        string CorePath(Core c)=>Path.Combine(dir,c.sha256+".so");
        static bool Hash(string s)=>s!=null&&s.Length==64&&System.Text.RegularExpressions.Regex.IsMatch(s,"^[0-9a-f]{64}$");
        static string Sha(byte[] b){using(var h=SHA256.Create())return BitConverter.ToString(h.ComputeHash(b)).Replace("-","").ToLowerInvariant();}
        void Save(){var p=Path.Combine(dir,"state.json");var tmp=p+".tmp";using(var f=new FileStream(tmp,FileMode.Create,FileAccess.Write,FileShare.None)){byte[] b=Encoding.UTF8.GetBytes(JsonSerializer.Serialize(state));f.Write(b,0,b.Length);f.Flush(true);}File.Move(tmp,p,true);}
        static Uri Server(string value){
            if(!Uri.TryCreate(value,UriKind.Absolute,out var u)||u.Scheme!="http"||u.UserInfo!=""||u.Query!=""||u.Fragment!=""||u.AbsolutePath!="/"||!IPAddress.TryParse(u.Host,out var ip))throw new InvalidDataException("invalid-local-server");
            byte[] a=ip.GetAddressBytes();if(a.Length!=4||!(a[0]==10||a[0]==127||a[0]==192&&a[1]==168||a[0]==172&&a[1]>=16&&a[1]<=31))throw new InvalidDataException("nonlocal-server");return u;
        }
        JsonDocument Verify(byte[] envelope){
            if(envelope.Length>16384)throw new InvalidDataException("envelope-size");
            using(var e=JsonDocument.Parse(envelope)){
                byte[] payload=Convert.FromBase64String(e.RootElement.GetProperty("payload").GetString());
                byte[] sig=Convert.FromBase64String(e.RootElement.GetProperty("signature").GetString());
                using(var rsa=RSA.Create()){rsa.ImportSubjectPublicKeyInfo(publicKey,out int used);if(used!=publicKey.Length||!rsa.VerifyData(payload,sig,HashAlgorithmName.SHA256,RSASignaturePadding.Pkcs1))throw new InvalidDataException("signature");}
                return JsonDocument.Parse(payload);
            }
        }
        bool ValidCore(Core c){if(c==null||!Hash(c.sha256)||c.size<52||c.size>Limit)return false;try{var b=File.ReadAllBytes(CorePath(c));return b.Length==c.size&&Sha(b)==c.sha256&&Elf(b);}catch{return false;}}
        public static bool Elf(byte[] b)=>b.Length>=52&&b[0]==127&&b[1]==69&&b[2]==76&&b[3]==70&&b[4]==1&&b[5]==1&&BitConverter.ToUInt16(b,16)==3&&BitConverter.ToUInt16(b,18)==40&&(BitConverter.ToUInt32(b,36)&0x400)==0;
        public bool LoadSelected(){
            lock(gate){
                Core c=state.selected;if(c==null)return false;
                if(!ValidCore(c)||c.sha256==state.failed){state.failed=c.sha256;state.selected=Fallback();Save();status="rejected-local-core";return false;}
                // Existing memfd loader and DllImport routing are reused. On any
                // load/routing failure, end this boot; don't mix native cores.
                state.pending=c;Save();trial=true;startedTicks=clock().Ticks;Interlocked.Exchange(ref lastFrameTicks,startedTicks);
                IntPtr h=loader(File.ReadAllBytes(CorePath(c)));if(h==IntPtr.Zero)throw new InvalidOperationException("debug-load-failed-restart-required");
                if(!probe(h)||!router(h))throw new InvalidOperationException("debug-contract-failed-restart-required");
                status="boot-trial";return true;
            }
        }
        public void Frame(){Interlocked.Increment(ref frames);Interlocked.Exchange(ref lastFrameTicks,clock().Ticks);}
        public void Pause(bool value){Interlocked.Exchange(ref paused,value?1:0);Interlocked.Exchange(ref lastFrameTicks,clock().Ticks);lock(gate){startedTicks=clock().Ticks;Interlocked.Exchange(ref frames,0);}}
        public void CleanExit(){lock(gate){state.pending=null;Save();}}
        public bool RestartRequested{get{lock(gate)return restart;}}
        public string Snapshot(){lock(gate)return JsonSerializer.Serialize(new{schema=1,contract=Contract,package_id=Package,status,error,sequence=state.selected?.sequence??0,staged=state.staged?.sequence??0,known_good=state.good?.sequence??0,trial,command_counter=state.command,restart_requested=restart,key_fingerprint=Sha(publicKey)});}
        public void Tick(){
            // Never executes networking, hashing or file writes on the UI thread.
            if(Interlocked.CompareExchange(ref busy,1,0)!=0)return;
            Task.Run(async()=>{try{
                string command=Marshal.PtrToStringAnsi(nv_tpk_debug_host_take());
                if(!string.IsNullOrEmpty(command)){if(!command.StartsWith("envelope="))throw new InvalidDataException("command-body");byte[] bytes=Convert.FromBase64String(Uri.UnescapeDataString(command.Substring(9).Replace("+"," ")));await Command(bytes);}
                AssessHealth();
                nv_tpk_debug_host_publish(Snapshot());
            }catch{lock(gate){error="debug-operation-rejected";}try{nv_tpk_debug_host_publish(Snapshot());}catch{}}
            finally{Interlocked.Exchange(ref busy,0);}});
        }
        void AssessHealth(){
                lock(gate){
                    if(state.selected!=null&&Volatile.Read(ref paused)==0&&clock().Ticks-Interlocked.Read(ref lastFrameTicks)>TimeSpan.FromSeconds(15).Ticks){state.failed=state.selected.sha256;state.selected=Fallback();state.pending=null;trial=false;restart=true;status="rollback-unresponsive";Save();}
                    // Boot success only confirms that the app can run. It does
                    // NOT certify performance or approve an optimisation.
                    if(trial&&Volatile.Read(ref paused)==0&&Interlocked.Read(ref frames)>=600&&clock().Ticks-startedTicks>TimeSpan.FromSeconds(30).Ticks){if(state.good==null||state.good.sha256!=state.selected.sha256)state.previous=state.good;state.good=state.selected;trial=false;status="boot-healthy-performance-unvalidated";Save();}
                }
        }
        public async Task Command(byte[] envelope){
            using(var doc=Verify(envelope)){
                var x=doc.RootElement;
                if(x.GetProperty("contract").GetString()!=Contract||x.GetProperty("package_id").GetString()!=Package||x.GetProperty("expires_utc").GetInt64()<DateTimeOffset.UtcNow.ToUnixTimeSeconds())throw new InvalidDataException("command-contract-expiry");
                string action=x.GetProperty("action").GetString();long counter=x.GetProperty("counter").GetInt64();
                lock(gate){if(counter<=state.command)throw new InvalidDataException("command-replay");state.command=counter;error="";Save();}
                if(action=="configure"){var u=Server(x.GetProperty("server").GetString());lock(gate){state.server=u.AbsoluteUri;status="configured";error="";Save();}}
                else if(action=="check")await Fetch();
                else if(action=="activate"){
                    lock(gate){if(!ValidCore(state.staged)||state.staged.sequence!=x.GetProperty("sequence").GetInt64()||state.staged.sha256!=x.GetProperty("sha256").GetString()||state.staged.sha256==state.failed)throw new InvalidDataException("activate-contract");state.selected=state.staged;state.pending=null;Save();status="activation-approved";restart=true;}
                }
                else if(action=="rollback"){lock(gate){if(state.selected!=null)state.failed=state.selected.sha256;state.selected=Fallback();state.pending=null;Save();status="rollback-requested";restart=true;}}
                else if(action=="disable"){lock(gate){state.server=null;state.selected=null;state.pending=null;Save();status="disabled";restart=true;}}
                else throw new InvalidDataException("unknown-action");
            }
        }
        void Prune(){
            foreach(var file in Directory.GetFiles(dir,"*.so")){
                string hash=Path.GetFileNameWithoutExtension(file);if(!Hash(hash))continue;
                bool keep=false;foreach(var c in new[]{state.staged,state.selected,state.good,state.previous})if(c!=null&&c.sha256==hash)keep=true;
                if(!keep)try{File.Delete(file);}catch{}
            }
        }
        public async Task Fetch(){
            using var deadline=new CancellationTokenSource(TimeSpan.FromSeconds(30));var token=deadline.Token;
            string server;lock(gate)server=state.server;if(server==null)throw new InvalidDataException("unconfigured");Uri u=Server(server);
            byte[] env;
            using(var response=await http.GetAsync(new Uri(u,"debug/latest.json"),HttpCompletionOption.ResponseHeadersRead,token)){
                response.EnsureSuccessStatusCode();using(var input=await response.Content.ReadAsStreamAsync())using(var output=new MemoryStream()){
                    byte[] b=new byte[4096];int n;while((n=await input.ReadAsync(b,0,b.Length,token))>0){if(output.Length+n>16384)throw new InvalidDataException("manifest-size");output.Write(b,0,n);}env=output.ToArray();
                }
            }
            using(var doc=Verify(env)){
                var m=doc.RootElement;
                if(m.GetProperty("schema").GetInt32()!=1||m.GetProperty("channel").GetString()!="s90c-debug"||m.GetProperty("contract").GetString()!=Contract||m.GetProperty("package_id").GetString()!=Package||m.GetProperty("abi").GetString()!="armv7-softfp"||m.GetProperty("expires_utc").GetInt64()<DateTimeOffset.UtcNow.ToUnixTimeSeconds())throw new InvalidDataException("manifest-contract");
                var c=new Core{sequence=m.GetProperty("sequence").GetInt64(),sha256=m.GetProperty("sha256").GetString(),size=m.GetProperty("size").GetInt32()};
                if(!Hash(c.sha256)||c.size<52||c.size>Limit||m.GetProperty("artifact").GetString()!="/artifacts/"+c.sha256+".so")throw new InvalidDataException("artifact-contract");
                lock(gate){if(c.sequence<=state.highest||c.sha256==state.failed)throw new InvalidDataException("stale-or-rejected");}
                string tmp=Path.Combine(dir,"download.tmp");
                using(var response=await http.GetAsync(new Uri(u,"artifacts/"+c.sha256+".so"),HttpCompletionOption.ResponseHeadersRead,token)){
                    response.EnsureSuccessStatusCode();if(response.Content.Headers.ContentLength!=c.size)throw new InvalidDataException("artifact-size");
                    using(var input=await response.Content.ReadAsStreamAsync())using(var output=new FileStream(tmp,FileMode.Create,FileAccess.Write,FileShare.None)){
                        byte[] b=new byte[65536];int total=0,n;while((n=await input.ReadAsync(b,0,b.Length,token))>0){total+=n;if(total>c.size)throw new InvalidDataException("artifact-overflow");await output.WriteAsync(b,0,n);}if(total!=c.size)throw new InvalidDataException("artifact-truncated");output.Flush(true);
                    }
                }
                byte[] core=File.ReadAllBytes(tmp);if(!Elf(core)||Sha(core)!=c.sha256)throw new InvalidDataException("artifact-hash");
                lock(gate){File.Move(tmp,CorePath(c),true);state.staged=c;state.highest=c.sequence;status="staged-awaiting-activation";Save();Prune();}
            }
        }
    }
}
#endif
