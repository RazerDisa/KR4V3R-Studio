using System;
using System.IO;
using System.IO.Compression;
using System.Net;
using System.Diagnostics;
using System.Security.Cryptography;
using System.Windows.Forms;
using System.Threading.Tasks;
using System.Text.RegularExpressions;

static class Install {
    const string Title="KR4V3R Studio • Silero v4 RU";
    const string Hash="896ab96347d5bd781ab97959d4fd6885620e5aab52405d3445626eb7c1414b00";
    static void Prepare(){
        string dir=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"KR4V3R-Voices");
        Directory.CreateDirectory(dir);
        string temp=Path.Combine(dir,Guid.NewGuid().ToString()), target=Path.Combine(dir,"v4.jit");
        string input=temp+".pt", stage=temp+".jit",backup=temp+".bak";
        try {
            ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
            using(var web=new WebClient())web.DownloadFile("https://models.silero.ai/models/tts/ru/v4_ru.pt",input);
            using(var sha=SHA256.Create())using(var file=File.OpenRead(input))
                if(BitConverter.ToString(sha.ComputeHash(file)).Replace("-","").ToLowerInvariant()!=Hash)
                    throw new InvalidDataException("Контрольная сумма модели не совпала.");
            using(var src=ZipFile.OpenRead(input))
            using(var dst=ZipFile.Open(stage,ZipArchiveMode.Create)){
                foreach(var e in src.Entries){
                    const string prefix="v4_ru/.data/";
                    if(!e.FullName.StartsWith(prefix,StringComparison.Ordinal))continue;
                    string path=e.FullName.Substring(prefix.Length);
                    if(Regex.IsMatch(path,@"^\d+\.storage$"))path="data/"+path;
                    else if(path=="ts_code/0/data.pkl"||path=="ts_code/0/constants.pkl")path=path.Substring(10);
                    else if(path.StartsWith("ts_code/code/",StringComparison.Ordinal))path=path.Substring(8);
                    else if(path!="version")continue;
                    using(var from=e.Open())using(var to=dst.CreateEntry("archive/"+path,CompressionLevel.NoCompression).Open())from.CopyTo(to);
                }
            }
            if(File.Exists(target))File.Replace(stage,target,backup);else File.Move(stage,target);
            try{
                var exe=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"bin","64bit","studio-runtime.exe");
                using(var p=Process.Start(new ProcessStartInfo(exe,"silero --test"){UseShellExecute=false,CreateNoWindow=true})){
                    if(!p.WaitForExit(180000)){p.Kill();throw new TimeoutException();}
                    if(p.ExitCode!=0)throw new IOException("Не удалось проверить голоса.");
                }
            }catch{
                if(File.Exists(backup))File.Replace(backup,target,null);else File.Delete(target);
                throw;
            }
            File.Delete(backup);
        }finally{File.Delete(input);File.Delete(stage);}
    }
    [STAThread] static int Main(string[] args){
        bool test=args.Length==1&&args[0]=="--test"&&Environment.GetEnvironmentVariable("GITHUB_ACTIONS")=="true";
        if(test){
            try{Prepare();return 0;}catch(Exception e){Console.Error.WriteLine(e);return 1;}
        }
        Application.EnableVisualStyles();
        if(MessageBox.Show("Скачать модель Silero v4 RU с models.silero.ai (около 40 МБ) и проверить пять голосов? Перед использованием ознакомьтесь с лицензией модели.",Title,MessageBoxButtons.YesNo)!=DialogResult.Yes)return 0;
        var form=new Form{Text=Title,Width=480,Height=110,ControlBox=false,StartPosition=FormStartPosition.CenterScreen};
        form.Controls.Add(new Label{Text="Загрузка и проверка голосов. Это может занять несколько минут.",Dock=DockStyle.Fill,Padding=new Padding(12)});
        form.Shown+=async (sender,e)=>{
            try{await Task.Run((Action)Prepare);MessageBox.Show("Все пять голосов готовы. Обновите раздел TTS в Studio.",Title);}
            catch(Exception error){MessageBox.Show(error.Message,Title);}
            finally{form.Close();}
        };
        Application.Run(form);return 0;
    }
}
