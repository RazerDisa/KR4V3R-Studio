namespace Voice {
// Words that name the length of the clip: "клип двадцать секунд", "клип на минуту".
const QString lengths = QStringLiteral(
    "на последние секунд секунды секунду минуту минуты полминуты пять шесть семь восемь девять десять пятнадцать "
    "двадцать тридцать сорок пятьдесят шестьдесят");
inline bool hit(Object data, QString key) {
    for (auto row : data["result"].toArray()) {
        auto word = row.toObject();
        if (word["word"] == key && word["conf"].toDouble() >= 0.8)
            return true;
    }
    return false;
}
inline void test() {
    Object data{
        {"result", Array{Object{{"word", "клип"}, {"conf", 0.9}}, Object{{"word", "шум"}, {"conf", 0.3}}}}};
    require(hit(data, "клип") && !hit(data, "шум") && !hit(data, "клипы"));
}
inline int run(QStringList args) {
#ifdef Q_OS_WIN
    _setmode(_fileno(stdin), _O_BINARY);
    auto path = QDir::toNativeSeparators(root + "/services/voice/vosk/libvosk.dll").toStdWString();
    auto dll = LoadLibraryExW(path.c_str(), nullptr,
                              LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    require(dll != nullptr);
    auto resolve = [dll](const char *name) {
        auto fn = GetProcAddress(dll, name);
        require(fn != nullptr);
        return fn;
    };
    using Handle = void *;
    reinterpret_cast<void (*)(int)>(resolve("vosk_set_log_level"))(-1);
    auto releaseModel = reinterpret_cast<void (*)(Handle)>(resolve("vosk_model_free"));
    auto releaseRec = reinterpret_cast<void (*)(Handle)>(resolve("vosk_recognizer_free"));
    auto model =
        reinterpret_cast<Handle (*)(const char *)>(resolve("vosk_model_new"))("vosk-model-small-ru-0.22");
    require(model != nullptr);
    auto freeModel = qScopeGuard([&] { releaseModel(model); });
    auto key = args.value(1);
    int rate = args.value(0).toInt();
    require(rate >= 8000 && rate <= 384000 && !key.isEmpty());
    if (reinterpret_cast<int (*)(Handle, const char *)>(resolve("vosk_model_find_word"))(
            model, key.toUtf8().constData()) < 0) {
        puts("UNKNOWN");
        fflush(stdout);
        return 1;
    }
    auto known = reinterpret_cast<int (*)(Handle, const char *)>(resolve("vosk_model_find_word"));
    Array grammar{key, "[unk]"};
    for (const auto &word : lengths.split(' '))
        if (word != key && known(model, word.toUtf8().constData()) >= 0)
            grammar.append(word);
    auto rec = reinterpret_cast<Handle (*)(Handle, float, const char *)>(resolve("vosk_recognizer_new_grm"))(
        model, float(rate), pack(grammar).constData());
    require(rec != nullptr);
    auto freeRec = qScopeGuard([&] { releaseRec(rec); });
    reinterpret_cast<void (*)(Handle, int)>(resolve("vosk_recognizer_set_words"))(rec, 1);
    auto acceptData =
        reinterpret_cast<int (*)(Handle, const char *, int)>(resolve("vosk_recognizer_accept_waveform"));
    auto result = reinterpret_cast<const char *(*)(Handle)>(resolve("vosk_recognizer_result"));
    if (args.contains("--test")) {
        require(acceptData(rec, Bytes(rate * 2, 0).constData(), rate * 2) >= 0);
        puts("VOICE_OK");
        return 0;
    }
    QElapsedTimer cooldown;
    puts("READY");
    fflush(stdout);
    char pcm[4096];
    while (auto count = fread(pcm, 1, sizeof pcm, stdin)) {
        int state = acceptData(rec, pcm, int(count));
        require(state >= 0);
        if (!state)
            continue;
        const auto heard = QJsonDocument::fromJson(result(rec)).object();
        if (hit(heard, key) && (!cooldown.isValid() || cooldown.elapsed() >= 15000)) {
            puts(("CLIP " + heard["text"].toString().remove("[unk]").simplified().left(200).toUtf8()).constData());
            fflush(stdout);
            cooldown.start();
        }
    }
    return 0;
#else
    Q_UNUSED(args)
    return 1;
#endif
}
} // namespace Voice
