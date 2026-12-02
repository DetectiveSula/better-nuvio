using System;using System.IO;using System.Text;using System.Text.Json;using System.Security.Cryptography;using System.Net;using System.Net.Http;using System.Threading;using System.Threading.Tasks;using System.Reflection;using NuvioTpk;
class FakeHttp:HttpMessageHandler {
 public byte[] Envelope,Core;public int Requests;
 protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request,CancellationToken cancel){Requests++;return Task.FromResult(new HttpResponseMessage(HttpStatusCode.OK){Content=new ByteArrayContent(request.RequestUri.AbsolutePath.EndsWith("latest.json")?Envelope:Core)});}
}
class Program {
 static int checks;
 static void Assert(bool x,string what){if(!x)throw new Exception(what);checks++;}
 static async Task Reject(Func<Task> f,string what){bool rejected=false;try{await f();}catch{rejected=true;}Assert(rejected,what);}
 static string Sha(byte[] b)=>Convert.ToHexString(SHA256.HashData(b)).ToLowerInvariant();
 static byte[] Envelope(object value,RSA key){byte[] raw=JsonSerializer.SerializeToUtf8Bytes(value);return JsonSerializer.SerializeToUtf8Bytes(new{payload=Convert.ToBase64String(raw),signature=Convert.ToBase64String(key.SignData(raw,HashAlgorithmName.SHA256,RSASignaturePadding.Pkcs1))});}
 static byte[] Core(int stamp){byte[] b=new byte[64];b[0]=127;b[1]=69;b[2]=76;b[3]=70;b[4]=1;b[5]=1;b[16]=3;b[18]=40;b[60]=(byte)stamp;return b;}
 static object Cmd(long count,string action,string server=null,long sequence=0,string sha256=null)=>new{contract=DebugUpdates.Contract,package_id=DebugUpdates.Package,counter=count,action,server,sequence,sha256,expires_utc=DateTimeOffset.UtcNow.ToUnixTimeSeconds()+300};
 static object Manifest(byte[] b,long seq,string artifact=null)=>new{schema=1,channel="s90c-debug",contract=DebugUpdates.Contract,package_id=DebugUpdates.Package,sequence=seq,sha256=Sha(b),size=b.Length,abi="armv7-softfp",artifact=artifact??"/artifacts/"+Sha(b)+".so",expires_utc=DateTimeOffset.UtcNow.ToUnixTimeSeconds()+300};
 static long Field(DebugUpdates host,string key)=>JsonDocument.Parse(host.Snapshot()).RootElement.GetProperty(key).GetInt64();
 static async Task Main(){
  string root=Path.Combine(Path.GetTempPath(),"nuvio-debughost-"+Guid.NewGuid().ToString("N"));Directory.CreateDirectory(root);
  try{
   using var key=RSA.Create(2048);using var wrong=RSA.Create(2048);byte[] pub=key.ExportSubjectPublicKeyInfo();byte[] b=Core(1);var fake=new FakeHttp{Core=b,Envelope=Envelope(Manifest(b,1),key)};DateTime time=DateTime.UtcNow;
   Func<DebugUpdates> make=()=>new DebugUpdates(root,pub,bytes=>{Assert(Sha(bytes)==Sha(b),"exact verified bytes reach loader");return new IntPtr(1);},h=>true,fake,h=>true,()=>time);
   var host=make();await Reject(()=>host.Command(Envelope(Cmd(1,"configure","http://127.0.0.1:8765/"),wrong)),"wrong signing key rejected");
   await Reject(()=>host.Command(Envelope(Cmd(1,"configure","http://8.8.8.8/"),key)),"public update server rejected");
   await host.Command(Envelope(Cmd(2,"configure","http://127.0.0.1:8765/"),key));
   await Reject(()=>host.Command(Envelope(Cmd(2,"disable"),key)),"command replay rejected");
   var expired=JsonSerializer.Deserialize<System.Collections.Generic.Dictionary<string,JsonElement>>(JsonSerializer.Serialize(Cmd(3,"disable")));
   expired["expires_utc"]=JsonSerializer.SerializeToElement(0);await Reject(()=>host.Command(Envelope(expired,key)),"expired command rejected");
   var stale=JsonSerializer.Deserialize<System.Collections.Generic.Dictionary<string,JsonElement>>(JsonSerializer.Serialize(Manifest(b,1)));
   stale["expires_utc"]=JsonSerializer.SerializeToElement(0);fake.Envelope=Envelope(stale,key);await Reject(()=>host.Fetch(),"expired manifest rejected");
   stale["expires_utc"]=JsonSerializer.SerializeToElement(DateTimeOffset.UtcNow.ToUnixTimeSeconds()+300);stale["contract"]=JsonSerializer.SerializeToElement("other-host");fake.Envelope=Envelope(stale,key);await Reject(()=>host.Fetch(),"wrong host contract rejected");
   fake.Envelope=new byte[16385];await Reject(()=>host.Fetch(),"oversized manifest rejected");
   fake.Envelope=Envelope(Manifest(b,1,"/artifacts/../../other.so"),key);await Reject(()=>host.Fetch(),"artifact traversal rejected");
   fake.Envelope=Envelope(Manifest(b,1),wrong);await Reject(()=>host.Fetch(),"manifest signature required");
   fake.Envelope=Envelope(Manifest(b,1),key);fake.Core=Core(9);await Reject(()=>host.Fetch(),"artifact hash mismatch rejected");
   fake.Core=b;await host.Fetch();Assert(Field(host,"staged")==1,"candidate staged");Assert(Field(host,"sequence")==0,"download does not activate");
   await Reject(()=>host.Fetch(),"monotonic sequence rejects repeats");
   await Reject(()=>host.Command(Envelope(Cmd(3,"activate",null,1,new string('0',64)),key)),"activation hash bound");
   await host.Command(Envelope(Cmd(4,"activate",null,1,Sha(b)),key));Assert(host.RestartRequested,"activation requests clean restart");Assert(host.LoadSelected(),"selected candidate loads through supplied memfd adapter");
   Assert(File.ReadAllText(Path.Combine(root,"perf-debug/state.json")).Contains("\"pending\":{\"sequence\":1"),"pending journal is durable before native trial");
   var recovered=make();Assert(Field(recovered,"sequence")==0,"incomplete trial rolls back offline to bundled core");Assert(!recovered.LoadSelected(),"failed candidate cannot boot-loop");
   // A separate fixture confirms boot health and pause handling. Synthetic
   // native load/probe adapters never execute ARM code on the Mac.
   string next=Path.Combine(root,"healthy");var happy=new DebugUpdates(next,pub,_=>new IntPtr(1),_=>true,fake,_=>true,()=>time);
   await happy.Command(Envelope(Cmd(1,"configure","http://127.0.0.1:8765/"),key));await happy.Fetch();await happy.Command(Envelope(Cmd(2,"activate",null,1,Sha(b)),key));happy.LoadSelected();
   var assess=typeof(DebugUpdates).GetMethod("AssessHealth",BindingFlags.Instance|BindingFlags.NonPublic);
   happy.Pause(true);time=time.AddSeconds(100);assess.Invoke(happy,null);Assert(Field(happy,"sequence")==1,"paused application is not marked stalled");
   happy.Pause(false);time=time.AddSeconds(31);for(int k=0;k<601;k++)happy.Frame();assess.Invoke(happy,null);Assert(Field(happy,"known_good")==1,"sustained active frames mark boot healthy");Assert(happy.Snapshot().Contains("performance-unvalidated"),"boot health does not certify speed");
   var afterHealth=new DebugUpdates(next,pub,_=>new IntPtr(1),_=>true,fake,_=>true,()=>time);
   Assert(Field(afterHealth,"sequence")==0,"unclean exit after boot health still recovers");
   // A second independent fixture checks clean exit and previous-good recovery.
   string cleanRoot=Path.Combine(root,"clean");var clean=new DebugUpdates(cleanRoot,pub,_=>new IntPtr(1),_=>true,fake,_=>true,()=>time);
   await clean.Command(Envelope(Cmd(1,"configure","http://127.0.0.1:8765/"),key));await clean.Fetch();await clean.Command(Envelope(Cmd(2,"activate",null,1,Sha(b)),key));clean.LoadSelected();
   time=time.AddSeconds(31);for(int k=0;k<601;k++)clean.Frame();assess.Invoke(clean,null);clean.CleanExit();
   var same=new DebugUpdates(cleanRoot,pub,_=>new IntPtr(1),_=>true,fake,_=>true,()=>time);Assert(Field(same,"sequence")==1,"clean termination preserves selected known-good core");same.LoadSelected();
   byte[] second=Core(2);fake.Core=second;fake.Envelope=Envelope(Manifest(second,2),key);await same.Fetch();await same.Command(Envelope(Cmd(3,"activate",null,2,Sha(second)),key));same.CleanExit();
   var trial2=new DebugUpdates(cleanRoot,pub,_=>new IntPtr(1),_=>true,fake,_=>true,()=>time);trial2.LoadSelected();
   var back=new DebugUpdates(cleanRoot,pub,_=>new IntPtr(1),_=>true,fake,_=>true,()=>time);Assert(Field(back,"sequence")==1,"failed second candidate recovers previous verified core offline");
   Assert(back.LoadSelected(),"previous core remains loadable");time=time.AddSeconds(16);assess.Invoke(back,null);Assert(Field(back,"sequence")==0,"unresponsive core returns to bundled fallback");
   Assert(!DebugUpdates.Elf(new byte[64]),"non ELF rejected");var hard=Core(2);hard[37]=4;Assert(!DebugUpdates.Elf(hard),"hard float ABI rejected");
   Console.WriteLine("PASS: "+checks+" debug-host checks: signatures, expiry contract, private server, replay, hash, ABI, staged activation, durable crash fallback, pause and health separation");
  }finally{Directory.Delete(root,true);}
 }
}
