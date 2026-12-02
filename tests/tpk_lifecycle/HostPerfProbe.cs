// Real Video host against the existing offline lifecycle fixture.
using System;
using System.Collections.Concurrent;
using System.Diagnostics;
using System.Globalization;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using NuvioTpk;
using Tizen.Multimedia;
class HostPerfProbe {
    static readonly ConcurrentQueue<Action> ui = new ConcurrentQueue<Action>();
    static readonly ConcurrentQueue<string> logs = new ConcurrentQueue<string>();
    static Video video;
    static void Entry(string name, params object[] args) => ((Delegate)typeof(Video).GetField(name, BindingFlags.NonPublic|BindingFlags.Instance).GetValue(video)).DynamicInvoke(args);
    static void Pump() { while(ui.TryDequeue(out var a))a(); }
    static void Wait(Func<bool> ready) { var sw=Stopwatch.StartNew(); while(!ready()&&sw.ElapsedMilliseconds<2000){Pump();Thread.Sleep(1);} if(!ready())throw new Exception("player did not respond"); }
    static double Field(string line,string name) {
        foreach(var part in line.Split(' '))if(part.StartsWith(name+"="))return double.Parse(part.Substring(name.Length+1),CultureInfo.InvariantCulture);
        throw new Exception("missing field: "+name);
    }
    static int Main() {
#if NV_PERF_HOST
        string sample=null;long frequency=Stopwatch.Frequency;
        for(int k=0;k<310&&sample==null;k++){
            long begin=frequency+k*frequency/60;HostFrameTiming.Begin(begin);
            sample=HostFrameTiming.End(begin,begin+frequency/1000,k%5==0?0:1);
        }
        if(sample==null||!sample.Contains("entry_gap_ms=16.67/16.67")||!sample.Contains("native_call_ms=1.00/1.00"))throw new Exception("frame metrics mismatch: "+sample);
        Console.WriteLine(sample);
        // Steady-state diagnostic overhead only; excludes the 5 s log emit.
        const int calls=200000;long checksum=0,startTicks=Stopwatch.GetTimestamp();
        for(int k=0;k<calls;k++){long a=Stopwatch.GetTimestamp();long b=Stopwatch.GetTimestamp();checksum+=b-a;}
        double baselineUs=(Stopwatch.GetTimestamp()-startTicks)*1e6/Stopwatch.Frequency/calls;
        startTicks=Stopwatch.GetTimestamp();
        for(int k=0;k<calls;k++){long a=Stopwatch.GetTimestamp();HostFrameTiming.Begin(a);long b=Stopwatch.GetTimestamp();HostFrameTiming.End(a,b,1);checksum+=b-a;}
        double instrumentedUs=(Stopwatch.GetTimestamp()-startTicks)*1e6/Stopwatch.Frequency/calls;
        GC.KeepAlive(checksum);
        Console.WriteLine(string.Format(CultureInfo.InvariantCulture,"[host-probe] timestamp_pair_us={0:F4} diagnostic_pair_us={1:F4} calls={2} (Mac steady-state, excludes log emit)",baselineUs,instrumentedUs,calls));
#endif
        NvVid.Registrar=(a,b,c,d,e,f,g)=>{};NvVid.RegistrarFaixas=a=>{};NvVid.RegistrarAspecto=a=>{};
        NvVid.Evento=(a,b,c)=>{};NvVid.LogNativo=s=>logs.Enqueue(s);NvVid.Faixa=(a,b,c)=>{};NvVid.FaixasFim=(a,b)=>{};
        video=new Video(()=>new Display(),a=>ui.Enqueue(a),System.IO.Path.GetTempPath(),1920,1080);
        var url=Marshal.StringToHGlobalAnsi("https://fixture.invalid/trailer");
        try { Entry("fAbrir",url,IntPtr.Zero); } finally { Marshal.FreeHGlobal(url); }
        // A delayed UI dispatcher must be distinguishable from a slow caller.
        Thread.Sleep(100);Pump();Wait(()=>Player.All.Count==1&&Player.All[0].Starts==1);
        Entry("fParar");Pump();Wait(()=>Player.All[0].Disposed);
#if NV_PERF_HOST
        bool opened=false,closed=false,queued=false;
        foreach(var line in logs) {
            if(line.StartsWith("[video-switch]")) {
                double sum=0;foreach(var key in new[]{"lock_ms","close_ms","release_queue_ms","metrics_ms","thread_start_ms","ui_dispatch_ms","command_post_ms"})sum+=Field(line,key);
                if(Math.Abs(sum-Field(line,"total_ms"))>.01)throw new Exception("switch phases do not add up");
                opened|=line.Contains("kind=open");closed|=line.Contains("kind=close");Console.WriteLine(line);
            }
            if(line.StartsWith("[video-ui]")){queued|=Field(line,"queue_ms")>=75;Console.WriteLine(line);}
        }
        if(!opened||!closed||!queued)throw new Exception("missing switch or queued UI metrics");
#else
        foreach(var line in logs)if(line.StartsWith("[video-switch]")||line.StartsWith("[video-ui]"))throw new Exception("debug timing leaked into ordinary host");
#endif
        Console.WriteLine("PASS: real open/close lifecycle; timing phases, delayed UI and release guard");return 0;
    }
}
