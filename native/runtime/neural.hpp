namespace Neural {
const QStringList voices{"aidar","baya","kseniya","xenia","eugene"};
using Speak = int (*)(const char *,const char *,int,short *,int);
inline Bytes generate(Speak speak,QString input,int speaker,int seconds) {
    require(speaker>=0&&speaker<voices.size());
    const QString letters=QStringLiteral("абвгдеёжзийклмнопрстуфхцчшщъыьэюя–…");
    const QByteArray codes="abvgde1jzi2klmnoprstufhc4w35y6789=#";
    const QStringList digits=QStringLiteral("ноль один два три четыре пять шесть семь восемь девять").split(' ');
    QString text;
    for(auto c:input.left(500).toLower()){
        if(c.isDigit()&&c.digitValue()>=0)text+=" "+digits[c.digitValue()]+" ";
        else if(c==QChar(0x2014))text+=QChar(0x2013);
        else if(c==QChar(0x2011))text+='-';
        else if(letters.contains(c)||QString("!+,-.:;?").contains(c))text+=c;
        else text+=' ';
    }
    text=text.simplified();
    Bytes pcm;
    const int limit=qBound(1,seconds,120)*24000;
    std::vector<short> buffer(size_t(limit),0);
    while(!text.isEmpty()&&pcm.size()/2<limit){
        int count=qMin(160,int(text.size()));
        if(count<text.size()){
            int pos=int(text.left(count).lastIndexOf(' '));
            if(pos>0)count=pos;
        }
        Bytes sentence,clean;
        for(auto c:text.left(count)){
            int i=int(letters.indexOf(c));
            char ch=i<0?c.toLatin1():codes.at(i);
            sentence+=ch;
            if((ch>='a'&&ch<='z')||(ch>='1'&&ch<='9')||ch=='-'||ch==' ')clean+=ch;
        }
        text=text.mid(count).trimmed();
        if(clean.trimmed().isEmpty())continue;
        int available=limit-int(pcm.size()/2);
        int n=speak(sentence.constData(),clean.constData(),speaker,buffer.data(),available);
        require(n>0&&n<=available);
        pcm.append(reinterpret_cast<const char*>(buffer.data()),n*2);
    }
    require(!pcm.isEmpty());
    Bytes wave;
    QDataStream out(&wave,QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF",4);out<<quint32(36+pcm.size());
    out.writeRawData("WAVEfmt ",8);out<<quint32(16)<<quint16(1)<<quint16(1)<<quint32(24000)
       <<quint32(48000)<<quint16(2)<<quint16(16);
    out.writeRawData("data",4);out<<quint32(pcm.size());
    wave+=pcm;
    return wave;
}
inline int run(bool test){
    const QString dir=root+"/services/silero";
#ifdef Q_OS_WIN
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    require(AddDllDirectory(QDir::toNativeSeparators(dir).toStdWString().c_str())!=nullptr);
#endif
    QLibrary lib(dir+"/kr-voice");
    lib.setLoadHints(QLibrary::PreventUnloadHint);
    auto load=reinterpret_cast<int(*)(const char*,int)>(lib.resolve("kr_load"));
    auto speak=reinterpret_cast<Speak>(lib.resolve("kr_speak"));
    require(load&&speak,"engine");
    auto data=readFile(qEnvironmentVariable("LOCALAPPDATA")+"/KR4V3R-Voices/v4.jit");
    require(load(data.constData(),int(data.size()))==1,"model");
    data.clear();
    if(test){
        QSet<Bytes> hashes;
        for(int i=0;i<voices.size();i++){
            auto wave=generate(speak,QStringLiteral("Проверка голоса."),i,10);
            require(wave.size()>4800&&wave.mid(44).count(char(0))<wave.size()-1044);
            hashes.insert(QCryptographicHash::hash(wave,QCryptographicHash::Sha256));
        }
        require(hashes.size()==5);output({{"voices",5}});return 0;
    }
    std::string line;
    while(std::getline(std::cin,line)){
        const auto msg=QJsonDocument::fromJson(Bytes::fromStdString(line)).object();
        try{
            auto wave=generate(speak,msg["text"].toString(),int(voices.indexOf(msg["voice"].toString())),msg["seconds"].toInt(20));
            auto encoded=wave.toBase64();
            fwrite(encoded.constData(),1,encoded.size(),stdout);puts("");
        }catch(const Failure &){puts("ERROR");}
        fflush(stdout);
    }
    return 0;
}
}
