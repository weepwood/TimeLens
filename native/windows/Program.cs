using System.Runtime.InteropServices;
using Windows.Graphics.Capture;
using Windows.Graphics.DirectX;
using Windows.Graphics.DirectX.Direct3D11;
using Windows.Graphics.Imaging;
using Windows.Media.Ocr;
using Windows.Globalization;
using WinRT;

static class Program
{
    [DllImport("kernel32.dll")]
    static extern int GetCurrentPackageFullName(ref uint length, nint buffer);
    [DllImport("d3d11.dll")]
    static extern int D3D11CreateDevice(nint adapter, uint type, nint software, uint flags,
        nint levels, uint count, uint sdk, out nint device, out uint level, out nint context);
    [DllImport("d3d11.dll")]
    static extern int CreateDirect3D11DeviceFromDXGIDevice(nint dxgi, out nint device);
    [DllImport("combase.dll", CharSet=CharSet.Unicode)]
    static extern int WindowsCreateString(string text, uint length, out nint value);
    [DllImport("combase.dll")]
    static extern int WindowsDeleteString(nint value);
    [DllImport("combase.dll")]
    static extern int RoGetActivationFactory(nint name, ref Guid id, out nint factory);
    static void Check(int hr) => Marshal.ThrowExceptionForHR(hr);

    static unsafe GraphicsCaptureItem Target(nint window)
    {
        const string name = "Windows.Graphics.Capture.GraphicsCaptureItem";
        var iid = new Guid("3628E81B-3CAC-4C60-B7F4-23CE0E0C3356");
        var itemId = new Guid("79C3F95B-31F7-4EC2-A464-632EF5D30760");
        Check(WindowsCreateString(name, (uint)name.Length, out var h));
        nint factory=0, item=0;
        try {
            Check(RoGetActivationFactory(h, ref iid, out factory));
            var create = (delegate* unmanaged[Stdcall]<nint,nint,Guid*,nint*,int>)(*(nint**)factory)[3];
            Check(create(factory,window,&itemId,&item));
            return GraphicsCaptureItem.FromAbi(item);
        } finally {
            if(item!=0) Marshal.Release(item);
            if(factory!=0) Marshal.Release(factory);
            WindowsDeleteString(h);
        }
    }

    static IDirect3DDevice Device()
    {
        var dxgiId = new Guid("54EC77FA-1377-44E6-8C32-88FD5F44C84C");
        nint dxgi=0, device=0;
        Check(D3D11CreateDevice(0,1,0,32,0,0,7,out var raw,out _,out var ctx));
        try {
            Check(Marshal.QueryInterface(raw,in dxgiId,out dxgi));
            Check(CreateDirect3D11DeviceFromDXGIDevice(dxgi,out device));
            return MarshalInterface<IDirect3DDevice>.FromAbi(device);
        } finally {
            foreach(var p in new[]{device,dxgi,ctx,raw}) if(p!=0) Marshal.Release(p);
        }
    }

    [DllImport("user32.dll")] static extern nint GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(nint window,out uint pid);
    [DllImport("user32.dll")] static extern bool IsIconic(nint window);
    record Request(long Handle,uint PID,int X,int Y,int Width,int Height);
    static void Verify(nint window,Request? req) {
        if(req==null)return;
        if(GetForegroundWindow()!=window || IsIconic(window) ||
           GetWindowThreadProcessId(window,out var pid)==0 || pid!=req.PID)
            throw new InvalidOperationException();
    }
    static async Task Probe(nint window,Request? req=null)
    {
        if(!GraphicsCaptureSession.IsSupported()) throw new NotSupportedException();
        Verify(window,req);
        var item = Target(window);
        using var device = Device();
        using var pool = Direct3D11CaptureFramePool.CreateFreeThreaded(device,
            DirectXPixelFormat.B8G8R8A8UIntNormalized,2,item.Size);
        using var session = pool.CreateCaptureSession(item);
        var ready = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
        pool.FrameArrived += (_,_) => ready.TrySetResult(true);
        session.IsCursorCaptureEnabled=false;
        Verify(window,req);
        session.StartCapture();
        await ready.Task.WaitAsync(TimeSpan.FromSeconds(6));
        using var frame = pool.TryGetNextFrame() ?? throw new InvalidOperationException();
        Verify(window,req);
        if(frame.ContentSize.Width!=item.Size.Width || frame.ContentSize.Height!=item.Size.Height ||
           frame.ContentSize.Width>OcrEngine.MaxImageDimension || frame.ContentSize.Height>OcrEngine.MaxImageDimension)
            throw new InvalidOperationException();
        using var source = await SoftwareBitmap.CreateCopyFromSurfaceAsync(frame.Surface);
        using var image=SoftwareBitmap.Copy(source);
        if(req!=null && (req.Width!=0||req.Height!=0)) {
            if(req.X<0||req.Y<0||req.Width<=0||req.Height<=0||
               (long)req.X+req.Width>100||(long)req.Y+req.Height>100) throw new ArgumentException();
            int w=image.PixelWidth,h=image.PixelHeight;
            var pixels=new Windows.Storage.Streams.Buffer(checked((uint)(w*h*4)));
            image.CopyToBuffer(pixels);
            var dataBytes=new byte[pixels.Length];
            using(var r=Windows.Storage.Streams.DataReader.FromBuffer(pixels)) r.ReadBytes(dataBytes);
            for(int y=h*req.Y/100;y<(h*(req.Y+req.Height)+99)/100;y++)
                for(int x=w*req.X/100;x<(w*(req.X+req.Width)+99)/100;x++){
                    int idx=(y*w+x)*4;
                    dataBytes[idx]=dataBytes[idx+1]=dataBytes[idx+2]=0;
                    dataBytes[idx+3]=255;
                }
            using var writer=new Windows.Storage.Streams.DataWriter();
            writer.WriteBytes(dataBytes);
            image.CopyFromBuffer(writer.DetachBuffer());
        }
        var texts=new List<string>();
        bool ok=true;
        foreach(var (lang,token) in new[]{("en-US","TIMELENS"),("zh-Hans-CN","时光机")}) {
            var engine=OcrEngine.TryCreateFromLanguage(new Language(lang));
            string result="unavailable";
            if(engine!=null) {
                var recognized=await engine.RecognizeAsync(image);
                texts.AddRange(recognized.Lines.Select(line=>line.Text));
                var text=recognized.Text.Replace(" ","");
                result=req!=null||text.Contains(token,StringComparison.OrdinalIgnoreCase) ? "ok" : "miss";
            }
            ok &= result=="ok";
        }
        if (!ok) { Environment.ExitCode=2; return; }
        using var stream=new Windows.Storage.Streams.InMemoryRandomAccessStream();
        var encoder=await BitmapEncoder.CreateAsync(BitmapEncoder.PngEncoderId,stream);
        encoder.SetSoftwareBitmap(image);
        await encoder.FlushAsync();
        stream.Seek(0);
        using var reader=new Windows.Storage.Streams.DataReader(stream.GetInputStreamAt(0));
        var data=new byte[checked((int)stream.Size)];
        await reader.LoadAsync((uint)data.Length);
        reader.ReadBytes(data);
        uint len=0;
        var packaged=GetCurrentPackageFullName(ref len,0)==122;
        var report=System.Text.Json.JsonSerializer.Serialize(new {
            Text=string.Join("\n",texts), Image=data, Packaged=packaged
        });
        Verify(window,req);
        if(req!=null && packaged) throw new InvalidOperationException();
        if(packaged) {
            var dir=Windows.Storage.ApplicationData.Current.LocalFolder.Path;
            File.WriteAllText(Path.Combine(dir,"probe.json"),report);
        } else Console.WriteLine(report);
        Environment.ExitCode=0;
    }

    [STAThread]
    static void Main(string[] args)
    {
        ApplicationConfiguration.Initialize();
        if(args.Length==1&&args[0]=="--capture"){
            Environment.ExitCode=1;
            try {
                var req=System.Text.Json.JsonSerializer.Deserialize<Request>(Console.ReadLine()??"");
                if(req==null||!Console.IsInputRedirected||!Console.IsOutputRedirected)return;
                Probe((nint)req.Handle,req).GetAwaiter().GetResult();
            } catch { Environment.ExitCode=1; }
            return;
        }
        using var form=new Form { Text=args.Contains("--activity-fixture")?"TimeLens Activity Fixture":"M0",BackColor=Color.White,ClientSize=new Size(620,235),
            StartPosition=FormStartPosition.CenterScreen, FormBorderStyle=args.Contains("--activity-fixture")?FormBorderStyle.FixedSingle:FormBorderStyle.FixedToolWindow };
        using var font=new Font("Microsoft YaHei",36);
        var sample=args.Contains("--second-sample")?"TIMELENS 8316\n桌面时光机":"TIMELENS 7429\n个人电脑时光机";
        form.Paint+=(_,e)=>e.Graphics.DrawString(sample,font,Brushes.Black,28,30);
        form.Shown+=async (_,_)=>{
            try {
                if(args.Contains("--activity-fixture")) {
                    form.TopMost=true; form.Activate();
                    form.BringToFront();
                    Console.WriteLine($"fixturePID={Environment.ProcessId}");
                    await Task.Delay(55000); Environment.ExitCode=0;
                } else { await Task.Delay(600); await Probe(form.Handle); }
            }
            catch(Exception e) { Console.Error.WriteLine($"probe={e.GetType().Name} hr={e.HResult:X}"); Environment.ExitCode=1; }
            finally {
                form.Close();
            }
        };
        Environment.ExitCode=1;
        Application.Run(form);
    }
}
