// KR4V3R Link for Windows 10/11, .NET Framework 4.8. No OBS, Node or webview.
using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Collections.Concurrent;
using System.Drawing;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Net.Security;
using System.Security.Authentication;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
using System.Diagnostics;
using System.Web.Script.Serialization;

class LinkForm : Form {
    const int Port=46973;
    static readonly string Root=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"KR4V3R-Link");
    readonly JavaScriptSerializer json=new JavaScriptSerializer();
    readonly ComboBox addresses=new ComboBox(), games=new ComboBox();
    readonly TextBox category=new TextBox(), gameId=new TextBox();
    readonly Label state=new Label(), current=new Label(), code=new Label();
    readonly ListBox saved=new ListBox();
    readonly Button start=new Button();
    readonly CheckBox keys=new CheckBox();
    readonly ConcurrentQueue<int> commands=new ConcurrentQueue<int>();
    readonly NotifyIcon tray=new NotifyIcon();
    readonly Dictionary<string,string[]> rules=new Dictionary<string,string[]>(StringComparer.OrdinalIgnoreCase);
    readonly System.Windows.Forms.Timer clock=new System.Windows.Forms.Timer();
    X509Certificate2 certificate;
    TcpListener server;
    UdpClient discovery;
    TcpClient peer;
    string paired="", snapshot="{}", fingerprint="";
    bool active=false, testing=false;
    int generation=0;
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr handle,out uint pid);
    [DllImport("user32.dll")] static extern bool RegisterHotKey(IntPtr h,int id,uint mods,uint key);
    [DllImport("user32.dll")] static extern bool UnregisterHotKey(IntPtr h,int id);
    static string Hex(byte[] bytes){return BitConverter.ToString(bytes).Replace("-","");}
    static string FileAt(string path){return Path.Combine(Root,path);}
    static bool Private(IPAddress ip){
        var b=ip.GetAddressBytes();
        return b.Length==4&&(b[0]==10||(b[0]==172&&b[1]>=16&&b[1]<=31)||(b[0]==192&&b[1]==168));
    }
    static X509Certificate2 Identity(bool temp){
        string path=FileAt("identity.bin");
        byte[] pfx;
        if(!temp&&File.Exists(path))pfx=ProtectedData.Unprotect(File.ReadAllBytes(path),null,DataProtectionScope.CurrentUser);
        else {
            using(var rsa=new RSACng(2048)){
                var req=new CertificateRequest("CN=KR4V3R Link",rsa,HashAlgorithmName.SHA256,RSASignaturePadding.Pkcs1);
                using(var cert=req.CreateSelfSigned(DateTimeOffset.UtcNow.AddDays(-1),DateTimeOffset.UtcNow.AddYears(5)))
                    pfx=cert.Export(X509ContentType.Pfx,"");
            }
            if(!temp)File.WriteAllBytes(path,ProtectedData.Protect(pfx,null,DataProtectionScope.CurrentUser));
        }
        return new X509Certificate2(pfx,"",X509KeyStorageFlags.UserKeySet);
    }
    static string Pin(X509Certificate2 cert){using(var sha=SHA256.Create())return Hex(sha.ComputeHash(cert.RawData));}
    static string TokenHash(string token){using(var sha=SHA256.Create())return Hex(sha.ComputeHash(Encoding.ASCII.GetBytes(token)));}
    T Put<T>(T c,int x,int y,int w,int h,string text) where T:Control {
        c.SetBounds(x,y,w,h);c.Text=text;
        if(c is Button){c.BackColor=Color.FromArgb(32,75,78);c.ForeColor=Color.White;((Button)(Control)c).FlatStyle=FlatStyle.Flat;}
        if(c is Label)c.ForeColor=Color.White;
        Controls.Add(c);return c;
    }
    void Games(){
        string before=games.Text;
        int own=Process.GetCurrentProcess().Id;var list=new SortedSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(var p in Process.GetProcesses())using(p){try{if(p.MainWindowHandle!=IntPtr.Zero&&p.Id!=own)list.Add(p.ProcessName+".exe");}catch{}}
        games.Items.Clear();games.Items.AddRange(list.Cast<object>().ToArray());games.Text=before;
    }
    void DrawRules(){
        saved.Items.Clear();
        foreach(var item in rules)saved.Items.Add(item.Key+"   →   "+item.Value[0]+(item.Value[1]==""?"":"   #"+item.Value[1]));
    }
    void SaveRules(){File.WriteAllText(FileAt("games.json"),json.Serialize(rules));DrawRules();}
    void Sample(){
        uint pid;
        string exe="";
        try{
            if(GetWindowThreadProcessId(GetForegroundWindow(),out pid)!=0)
                using(var p=Process.GetProcessById((int)pid))exe=p.ProcessName+".exe";
        }catch{}
        string[] rule;
        if(rules.TryGetValue(exe,out rule)){
            current.Text="В кадре по активному окну • "+rule[0];
            snapshot=json.Serialize(new {probe=true,kind="game",exe=exe,title=rule[0],gameId=rule[1]});
        }else{
            current.Text=exe==""?"Не удалось определить окно • категория сохранена":"Вне списка игр • рабочий стол";
            snapshot=json.Serialize(new {probe=true,kind=exe==""?"unknown":"desktop"});
        }
    }
    void SetKeys(bool on){
        for(int i=0;i<4;i++)UnregisterHotKey(Handle,310+i);
        if(!on)return;
        for(int i=0;i<4;i++)if(!RegisterHotKey(Handle,310+i,0x4003,(uint)(0x75+i))){
            keys.Checked=false;MessageBox.Show("Сочетание Ctrl+Alt+F"+(6+i)+" занято. Клавиши отключены.");return;
        }
    }
    protected override void WndProc(ref Message msg){
        if(msg.Msg==0x312&&active&&keys.Checked){
            int index=msg.WParam.ToInt32()-310;
            if(index>=0&&index<4&&commands.Count<4)commands.Enqueue(index);
        }
        base.WndProc(ref msg);
    }
    void Halt(){
        generation++;active=false;SetKeys(false);
        if(peer!=null)peer.Close();if(server!=null)server.Stop();if(discovery!=null)discovery.Close();
        peer=null;server=null;discovery=null;addresses.Enabled=true;start.Text="Запустить";
        state.Text="Передача остановлена";
    }
    async Task Discover(UdpClient socket,int session){
        try{
            while(session==generation){
                var packet=await socket.ReceiveAsync();
                if(!Private(packet.RemoteEndPoint.Address)||Encoding.ASCII.GetString(packet.Buffer)!="KR4V3R-LINK-1")continue;
                var reply=Encoding.UTF8.GetBytes("KR4V3R-LINK-1 "+addresses.Text+" "+Environment.MachineName);
                await socket.SendAsync(reply,reply.Length,packet.RemoteEndPoint);
            }
        }catch(Exception){if(session==generation)state.Text="Поиск недоступен. Используйте адрес вручную.";}
    }
    static async Task<string> ReadToken(SslStream stream){
        var data=new byte[64];int n=0;
        while(n<data.Length){
            int len=await stream.ReadAsync(data,n,data.Length-n);
            if(len<=0)throw new IOException();n+=len;
        }
        string token=Encoding.ASCII.GetString(data);
        if(!Regex.IsMatch(token,"^[0-9a-f]{64}$"))throw new IOException();
        return TokenHash(token);
    }
    static async Task Write(SslStream stream,string text){
        var data=Encoding.UTF8.GetBytes(text+"\n");
        await stream.WriteAsync(data,0,data.Length);
    }
    static async Task<T> Timeout<T>(Task<T> t){
        if(await Task.WhenAny(t,Task.Delay(9000))!=t)throw new TimeoutException();
        return await t;
    }
    static async Task Wait(Task t){
        if(await Task.WhenAny(t,Task.Delay(9000))!=t)throw new TimeoutException();
        await t;
    }
    async Task Serve(TcpClient client,int session){
        var ip=((IPEndPoint)client.Client.RemoteEndPoint).Address;
        if(!Private(ip)&&!(testing&&IPAddress.IsLoopback(ip)))return;
        using(var tls=new SslStream(client.GetStream(),false)){
            await Wait(tls.AuthenticateAsServerAsync(certificate,false,SslProtocols.Tls12,false));
            var id=await Timeout(ReadToken(tls));
            if(session!=generation)return;
            if(paired==""&&!testing){
                if(MessageBox.Show(this,"Разрешить Studio с адреса "+ip+" получать активную игру и назначенные команды? Подтверждайте только свой ПК.","Сопряжение",MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.Yes||session!=generation)return;
                File.WriteAllText(FileAt("peer.txt"),id);paired=id;
            }
            if(!testing&&paired!=id)return;
            if(testing)snapshot=json.Serialize(new {probe=true,kind="game",exe="fixture.exe",title="Fixture",gameId="123"});
            else{
                state.Text="Подключено • "+ip;
                int discard;
                while(commands.TryDequeue(out discard)){}
                active=true;SetKeys(keys.Checked);
            }
            int k;
            var probe=new byte[1];
            var read=tls.ReadAsync(probe,0,1);
            while(session==generation){
                await Wait(Write(tls,snapshot));
                if(commands.TryDequeue(out k))await Wait(Write(tls,json.Serialize(new {kind="key",slot=k})));
                var tick=Task.Delay(700);
                if(await Task.WhenAny(read,tick)==read){
                    if(await read!=1||probe[0]!=(byte)'?')return;
                    await Wait(Write(tls,"{\"kind\":\"pong\"}"));
                    read=tls.ReadAsync(probe,0,1);
                }
                await tick;
            }
        }
    }
    async void Begin(){
        Halt();
        int session=generation;
        try{
            var ip=IPAddress.Parse(addresses.Text);
            if(!Private(ip))throw new IOException();
            server=new TcpListener(ip,Port);server.Start(2);
            File.WriteAllText(FileAt("address.txt"),ip.ToString());
            addresses.Enabled=false;start.Text="Остановить";
            try{discovery=new UdpClient(Port);_ = Discover(discovery,session);}catch(SocketException){}
            while(session==generation){
                state.Text="Ожидаю Studio • "+ip;
                using(var client=await server.AcceptTcpClientAsync()){
                    if(session!=generation)return;
                    peer=client;
                    try{await Serve(client,session);}catch(Exception){}
                    if(session!=generation)return;
                    active=false;SetKeys(false);peer=null;
                }
                await Task.Delay(600);
            }
        }catch(Exception){if(session==generation){Halt();state.Text="Проверьте сетевой адрес и порт 46973";}}
    }
    LinkForm(bool test){
        testing=test;
        if(!test)Directory.CreateDirectory(Root);
        certificate=Identity(test);fingerprint=Pin(certificate);
        if(test)return;
        if(File.Exists(FileAt("peer.txt")))paired=File.ReadAllText(FileAt("peer.txt"));
        if(File.Exists(FileAt("games.json")))foreach(var item in json.Deserialize<Dictionary<string,string[]>>(File.ReadAllText(FileAt("games.json"))))rules[item.Key]=item.Value;
        Text="KR4V3R Link • игровой ПК";ClientSize=new Size(650,585);Font=new Font("Segoe UI",10);AutoScaleMode=AutoScaleMode.Dpi;
        BackColor=Color.FromArgb(15,21,28);FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
        var heading=Put(new Label(),18,14,610,34,"KR4V3R Link    /    Игровой ПК");heading.Font=new Font(Font.FontFamily,15,FontStyle.Bold);heading.ForeColor=Color.Turquoise;
        Put(new Label(),18,53,610,43,"Видео и звук передаёт NDI. Link отправляет только выбранную игру, состояние рабочего стола и назначенные команды.");
        Put(addresses,18,103,198,30,"");addresses.DropDownStyle=ComboBoxStyle.DropDownList;
        foreach(var nic in NetworkInterface.GetAllNetworkInterfaces())if(nic.OperationalStatus==OperationalStatus.Up)
            foreach(var ip in nic.GetIPProperties().UnicastAddresses)if(Private(ip.Address))addresses.Items.Add(ip.Address.ToString());
        if(addresses.Items.Count>0)addresses.SelectedIndex=0;
        Put(start,226,100,150,33,"Запустить").Click+=(s,e)=>{if(server!=null)Halt();else Begin();};
        Put(new Button(),388,100,240,33,"Забыть сопряжение").Click+=(s,e)=>{Halt();File.Delete(FileAt("peer.txt"));paired="";};
        Put(code,18,145,610,30,"Код для Studio     "+fingerprint.Substring(0,12));code.ForeColor=Color.Turquoise;code.Font=new Font(Font.FontFamily,12,FontStyle.Bold);
        Put(state,18,181,610,26,"Выберите адрес локальной сети и нажмите «Запустить»");
        Put(new Label(),18,213,220,24,"Процесс игры");Put(new Label(),246,213,206,24,"Категория Twitch");Put(new Label(),465,213,162,24,"ID (необязательно)");
        Put(games,18,238,217,30,"");games.DropDown+=(s,e)=>Games();
        Put(category,246,238,206,30,"");Put(gameId,465,238,163,30,"");
        Put(new Button(),18,278,300,32,"Сохранить игру").Click+=(s,e)=>{
            var exe=games.Text.Trim();var title=category.Text.Trim();var id=gameId.Text.Trim();
            if(exe.Length>120||!Regex.IsMatch(exe,@"^[\p{L}0-9 _().+-]+\.exe$",RegexOptions.IgnoreCase)||title.Length<1||title.Length>100||!Regex.IsMatch(id,"^[0-9]{0,15}$")){
                MessageBox.Show("Выберите .exe, введите название категории и проверьте ID.");return;
            }
            rules[exe]=new[]{title,id};SaveRules();Sample();
        };
        Put(new Button(),328,278,300,32,"Убрать из списка").Click+=(s,e)=>{if(saved.SelectedIndex>=0){rules.Remove(rules.Keys.ElementAt(saved.SelectedIndex));SaveRules();}};
        Put(saved,18,321,610,104,"");DrawRules();
        saved.SelectedIndexChanged+=(s,e)=>{if(saved.SelectedIndex>=0){var item=rules.ElementAt(saved.SelectedIndex);games.Text=item.Key;category.Text=item.Value[0];gameId.Text=item.Value[1];}};
        Put(keys,18,428,610,30,"Передавать Ctrl + Alt + F6 / F7 / F8 / F9 на назначенные кнопки Пульта").ForeColor=Color.White;
        keys.CheckedChanged+=(s,e)=>SetKeys(active&&keys.Checked);
        Put(current,18,466,610,25,"");Put(new Label(),18,500,610,30,"Сверните окно в трей для работы в фоне. Закрытие отключит Link.");
        var startup=Put(new CheckBox(),18,537,610,32,"Запускать Link при входе в Windows на этом ПК");
        startup.ForeColor=Color.White;
        const string runKey=@"Software\Microsoft\Windows\CurrentVersion\Run";
        const string entry="KR4V3R-Link";
        string command="\""+Application.ExecutablePath+"\" --startup";
        try{
            using(var reg=Microsoft.Win32.Registry.CurrentUser.OpenSubKey(runKey))
                startup.Checked=reg!=null&&String.Equals(reg.GetValue(entry) as string,command,StringComparison.OrdinalIgnoreCase);
        }catch{startup.Enabled=false;}
        startup.Click+=(s,e)=>{
            try{
                using(var reg=Microsoft.Win32.Registry.CurrentUser.CreateSubKey(runKey)){
                    if(startup.Checked)reg.SetValue(entry,command);
                    else reg.DeleteValue(entry,false);
                }
            }catch{startup.Checked=!startup.Checked;MessageBox.Show("Не удалось изменить автозапуск Windows.");}
        };
        var addressFile=FileAt("address.txt");
        string last=File.Exists(addressFile)?File.ReadAllText(addressFile).Trim():"";
        if(addresses.Items.Contains(last))addresses.SelectedItem=last;
        if(Environment.GetCommandLineArgs().Contains("--startup"))Shown+=(s,e)=>{
            if(paired!=""&&addresses.Items.Contains(last)){
                Begin();
                if(server!=null)WindowState=FormWindowState.Minimized;
            }else state.Text="Проверьте адрес и сопряжение. Нажмите «Запустить».";
        };
        clock.Interval=500;clock.Tick+=(s,e)=>Sample();Sample();clock.Start();
        tray.Icon=SystemIcons.Application;tray.Text="KR4V3R Link";tray.DoubleClick+=(s,e)=>{Show();WindowState=FormWindowState.Normal;Activate();tray.Visible=false;};
        Resize+=(s,e)=>{if(WindowState==FormWindowState.Minimized){tray.Visible=true;Hide();}};
        FormClosing+=(s,e)=>{Halt();tray.Dispose();certificate.Dispose();};
    }
    async Task Fixture(string path){
        var listener=new TcpListener(IPAddress.Loopback,0);listener.Start();
        File.WriteAllText(path,((IPEndPoint)listener.LocalEndpoint).Port+" "+fingerprint,Encoding.ASCII);
        using(var client=await listener.AcceptTcpClientAsync())await Serve(client,generation);
        listener.Stop();
    }
    [STAThread] static int Main(string[] args){
        try{
            if(args.Length==2&&args[0]=="--fixture"&&Environment.GetEnvironmentVariable("GITHUB_ACTIONS")=="true"){
                SynchronizationContext.SetSynchronizationContext(null);
                using(var form=new LinkForm(true)){SynchronizationContext.SetSynchronizationContext(null);form.Fixture(args[1]).GetAwaiter().GetResult();}
                return 0;
            }
            Application.EnableVisualStyles();Application.Run(new LinkForm(false));return 0;
        }catch(Exception e){if(args.Length==2&&args[0]=="--fixture"){Console.Error.WriteLine(e.Message);return 1;}MessageBox.Show(e.Message,"KR4V3R Link");return 1;}
    }
}
