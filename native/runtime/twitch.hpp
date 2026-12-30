namespace Twitch {
const QString oauth = "https://id.twitch.tv/oauth2/";
const QString scopes =
    "clips:edit channel:manage:broadcast moderator:manage:shoutouts moderator:read:followers "
    "channel:read:subscriptions bits:read user:read:chat user:write:chat";
const QString extended = " moderator:manage:announcements moderator:manage:chat_settings "
                         "moderator:manage:chat_messages channel:edit:commercial channel:manage:redemptions";
inline Bytes protect(Bytes data, bool decrypt) {
#ifdef Q_OS_WIN
    DATA_BLOB input{DWORD(data.size()), reinterpret_cast<BYTE *>(data.data())}, result{};
    auto ok = decrypt ? CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                                           CRYPTPROTECT_UI_FORBIDDEN, &result)
                      : CryptProtectData(&input, nullptr, nullptr, nullptr, nullptr,
                                         CRYPTPROTECT_UI_FORBIDDEN, &result);
    require(ok, "account");
    Bytes out(reinterpret_cast<char *>(result.pbData), result.cbData);
    SecureZeroMemory(result.pbData, result.cbData);
    LocalFree(result.pbData);
    return out;
#else
    Q_UNUSED(data)
    Q_UNUSED(decrypt)
    throw Failure{"unsupported"};
#endif
}
inline Bytes encode(Object form) {
    Bytes data;
    for (auto key : form.keys()) {
        if (!data.isEmpty())
            data += '&';
        data += QUrl::toPercentEncoding(key) + '=' +
                QUrl::toPercentEncoding(form.value(key).toVariant().toString());
    }
    return data;
}
struct Session {
    QNetworkAccessManager net;
    QString client, uid, path, previous;
    Object state;
    bool automation = false;
    std::function<Object(QString, Object, Object, Bytes)> mock;
    Bytes access() const { return state.value("token").toObject().value("access_token").toString().toUtf8(); }
    Object request(QString url, Bytes verb = "GET", Bytes body = {}, bool helix = false) {
        QNetworkRequest req{QUrl(url)};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        req.setTransferTimeout(12000);
        req.setRawHeader("Content-Type", helix ? "application/json" : "application/x-www-form-urlencoded");
        if (helix) {
            req.setRawHeader("Client-Id", client.toUtf8());
            req.setRawHeader("Authorization", "Bearer " + access());
        } else if (url == oauth + "validate")
            req.setRawHeader("Authorization", "OAuth " + access());
        QEventLoop loop;
        auto reply = net.sendCustomRequest(req, verb, body);
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, reply, &QNetworkReply::abort);
        timer.start(16000);
        if (!reply->isFinished())
            loop.exec();
        auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        auto data = reply->readAll();
        reply->deleteLater();
        auto obj = QJsonDocument::fromJson(data).object();
        if (status < 200 || status >= 300 || reply->error() != QNetworkReply::NoError) {
            auto message = obj["message"].toString();
            if (url == oauth + "token" && (message == "slow_down" || message == "authorization_pending"))
                throw Failure{message, status};
            throw Failure{status == 401 || status == 403 || status == 400 ? "access" : "network", status};
        }
        return obj;
    }
    Object token(Object form) { return request(oauth + "token", "POST", encode(form)); }
    void login(QString scope) {
        auto dev = request(oauth + "device", "POST", encode({{"client_id", client}, {"scopes", scope}}));
        auto code = dev["user_code"].toString();
        require(!code.isEmpty() && !dev["device_code"].toString().isEmpty(), "account");
        output({{"code", code}});
        QElapsedTimer clock;
        clock.start();
        int interval = qBound(1, dev["interval"].toInt(5), 1800);
        while (clock.elapsed() / 1000 + interval < qMin(1800, dev["expires_in"].toInt())) {
            QThread::sleep(interval);
            try {
                state = {{"client", client},
                         {"token", token({{"client_id", client},
                                          {"scopes", scope},
                                          {"device_code", dev.value("device_code")},
                                          {"grant_type", "urn:ietf:params:oauth:grant-type:device_code"}})}};
                return;
            } catch (const Failure &e) {
                if (e.reason == "slow_down")
                    interval += 5;
                else if (e.reason != "authorization_pending")
                    throw;
            }
        }
        throw Failure{"account"};
    }
    void persist() { save(path, protect(pack(state), false)); }
    void validate(bool fresh, bool refresh) {
        require(!access().isEmpty(), "account");
        Object account;
        try {
            account = request(oauth + "validate");
        } catch (const Failure &e) {
            if (e.status != 401 || !refresh || fresh)
                throw;
            auto old = state["token"].toObject().value("refresh_token").toString();
            require(!old.isEmpty(), "account");
            auto next =
                token({{"client_id", client}, {"grant_type", "refresh_token"}, {"refresh_token", old}});
            require(!next["access_token"].toString().isEmpty(), "account");
            if (next.value("refresh_token").toString().isEmpty())
                next["refresh_token"] = old;
            state["token"] = next;
            persist();
            account = request(oauth + "validate");
        }
        uid = account["user_id"].toString();
        require(matches(uid, "[0-9]+") && account["client_id"] == client && (fresh || state["uid"] == uid),
                "account");
        auto grants = account["scopes"].toArray();
        for (auto scope : (automation ? scopes : QString("channel:read:stream_key")).split(' '))
            require(grants.contains(scope), "account");
        state["uid"] = uid;
        state["login"] = account.value("login");
        state["grants"] = grants;
        if (fresh)
            persist();
    }
    void logout() {
        require(!QFileInfo::exists(path) || QFile::remove(path), "disk");
        request(oauth + "revoke", "POST",
                encode({{"client_id", client}, {"token", QString::fromUtf8(access())}}));
    }
    Object api(QString route, Object query = {}, Object body = {}, Bytes method = "GET", bool retry = true) {
        if (mock)
            return mock(route, query, body, method);
        auto url = "https://api.twitch.tv/helix/" + route;
        if (!query.isEmpty())
            url += "?" + QString::fromLatin1(encode(query));
        try {
            return request(url, method, body.isEmpty() ? Bytes() : pack(body), true);
        } catch (const Failure &e) {
            if (!retry || e.status != 401)
                throw;
            validate(false, true);
            return api(route, query, body, method, false);
        }
    }
    static Object first(Object data) {
        auto arr = data["data"].toArray();
        require(!arr.isEmpty(), "access");
        return arr.first().toObject();
    }
    Object action(const Object msg) {
        auto op = msg["op"].toString(), tag = msg["tag"].toString(), text = msg["text"].toString();
        Object channel{{"broadcaster_id", uid}}, mod{{"broadcaster_id", uid}, {"moderator_id", uid}};
        try {
            auto now = QDateTime::currentSecsSinceEpoch();
            require(op == "totals" || now - msg["created"].toInteger(now) <= 15);
            if(op=="musicCreate"||op=="musicSettle"){
                require(music&&state["grants"].toArray().contains("channel:manage:redemptions"));
                QString route="channel_points/custom_rewards";
                if(op=="musicCreate"){
                    int cost=msg["cost"].toInt();
                    require(cost>0&&cost<=1000000&&!text.trimmed().isEmpty()&&text.size()<=45);
                    auto result=first(api(route,channel,{{"title",text.trimmed()},{"cost",cost},
                        {"is_user_input_required",true},{"should_redemptions_skip_request_queue",false},
                        {"prompt",QStringLiteral("Название трека из библиотеки без расширения")}},"POST"));
                    require(!result["id"].toString().isEmpty());
                    return {{"done",op},{"rewardId",result["id"]},{"title",text}};
                }
                auto id=msg["requestId"].toString(),reward=msg["rewardId"].toString();
                require(matches(id,"[a-zA-Z0-9-]{1,80}")&&matches(reward,"[a-zA-Z0-9-]{1,80}")&&
                        msg["channelId"]==uid&&msg["refund"].isBool());
                auto status=msg["refund"].toBool()?"CANCELED":"FULFILLED";
                auto result=first(api(route+"/redemptions",{{"broadcaster_id",uid},{"reward_id",reward},{"id",id}},
                    {{"status",status}},"PATCH"));
                require(result["id"]==id&&result["status"].toString().toUpper()==status);
                return {{"done",op},{"tag",tag},{"refund",msg["refund"]}};
            }
            if (op == "totals") {
                Object values;
                for (auto key : QStringList{"followers", "subscribers"}) {
                    try {
                        auto data = api(key == "followers" ? "channels/followers" : "subscriptions",
                                        {{"broadcaster_id", uid}, {"first", 1}});
                        if (data.contains("total"))
                            values[key] = data.value("total");
                    } catch (const Failure &) {
                    }
                }
                return {{"totals", values}};
            } else if (op == "clip") {
                channel["duration"] = qBound(5, msg["duration"].toInt(30), 60);
                first(api("clips", channel, {}, "POST"));
            } else if (op == "marker")
                api("streams/markers", {},
                    {{"user_id", uid}, {"description", text.isEmpty() ? "KR4V3R Studio" : text.left(140)}},
                    "POST");
            else if (op == "title")
                api("channels", channel, {{"title", text.trimmed().left(140)}}, "PATCH");
            else if (op == "ad") {
                int length = msg["length"].toInt(30);
                require(length >= 30 && length <= 180 && length % 30 == 0);
                channel["length"] = length;
                api("channels/commercial", {}, channel, "POST");
            } else if (op == "notice")
                api("chat/announcements", mod,
                    {{"message", text.left(450)}, {"color", msg["color"].toString("primary")}}, "POST");
            else if (op == "clearChat")
                api("moderation/chat", mod, {}, "DELETE");
            else if (op == "chatMode" || op == "reward") {
                bool reward = op == "reward";
                auto choice = msg["choice"].toString();
                if (choice.isEmpty())
                    choice = "toggle";
                QString field, route = reward ? "channel_points/custom_rewards" : "chat/settings";
                Object row, params = mod;
                if (reward) {
                    auto rows =
                        api(route, {{"broadcaster_id", uid}, {"only_manageable_rewards", "true"}})["data"]
                            .toArray();
                    auto id = msg["rewardId"].toString();
                    for (auto v : rows) {
                        auto r = v.toObject();
                        if (id.isEmpty() ? r["title"].toString().compare(msg["reward"].toString(),
                                                                         Qt::CaseInsensitive) == 0
                                         : r["id"] == id) {
                            row = r;
                            break;
                        }
                    }
                    require(!row["id"].toString().isEmpty());
                    params = channel;
                    params["id"] = row.value("id");
                    field = matches(choice, "pause|unpause|togglePause") ? "is_paused" : "is_enabled";
                } else {
                    Object modes{{"emote", "emote_mode"},
                                 {"followers", "follower_mode"},
                                 {"slow", "slow_mode"},
                                 {"subs", "subscriber_mode"},
                                 {"unique", "unique_chat_mode"}};
                    field = modes.value(msg["mode"].toString()).toString();
                    require(!field.isEmpty());
                    row = first(api(route, params));
                }
                require(
                    row[field].isBool() &&
                    matches(choice, reward ? "on|off|pause|unpause|toggle|togglePause" : "on|off|toggle"));
                bool on =
                    choice.startsWith("toggle") ? !row[field].toBool() : choice == "on" || choice == "pause";
                Object patch{{field, on}};
                if (on && field == "slow_mode")
                    patch["slow_mode_wait_time"] = qBound(3, msg["seconds"].toInt(30), 120);
                if (on && field == "follower_mode")
                    patch["follower_mode_duration"] = qBound(0, msg["minutes"].toInt(), 129600);
                api(route, params, patch, "PATCH");
            } else if (op == "shout") {
                auto login = msg["login"].toString();
                require(matches(login, "[a-z0-9_]{1,25}"));
                auto id = first(api("users", {{"login", login}}))["id"].toString();
                require(!id.isEmpty());
                api("chat/shoutouts",
                    {{"from_broadcaster_id", uid}, {"moderator_id", uid}, {"to_broadcaster_id", id}}, {},
                    "POST");
            } else if (op == "announce") {
                channel["sender_id"] = uid;
                channel["message"] = text.left(450);
                require(first(api("chat/messages", {}, channel, "POST"))["is_sent"].toBool());
            } else if (op == "category" || op == "undo") {
                auto game = op == "undo" ? previous : msg["game"].toString();
                if (game.isEmpty() && op == "category")
                    game = first(api("games", {{"name", msg.value("title")}}))["id"].toString();
                require(matches(game, "[0-9]+"));
                auto before = first(api("channels", channel))["game_id"].toString();
                if (before != game) {
                    api("channels", channel, {{"game_id", game}}, "PATCH");
                    previous = before;
                }
            } else
                throw Failure{"command"};
            return {{"done", op}, {"tag", tag}};
        } catch (const Failure &e) {
            return {{"failed", op}, {"tag", tag}, {"status", e.status}};
        }
    }
    QQueue<QString> seen;
    Object event(Object packet) {
        const auto meta = packet["metadata"].toObject(),
                   item = packet["payload"].toObject().value("event").toObject();
        auto key = meta["message_id"].toString(), kind = meta["subscription_type"].toString();
        if (key.isEmpty() || seen.contains(key))
            return {};
        seen.enqueue(key);
        if (seen.size() > 2048)
            seen.dequeue();
        auto source = item["source_broadcaster_user_id"].toString();
        if (kind.startsWith("channel.chat.") && !source.isEmpty() && source != uid)
            return {};
        if(votes&&(kind.startsWith("channel.poll.")||kind.startsWith("channel.prediction."))){
            if(item["broadcaster_user_id"]!=uid)return {};
            bool prediction=kind.startsWith("channel.prediction.");
            auto winner=item["winning_outcome_id"].toString();
            Array rows;
            if(item["status"]!="canceled"&&item["status"]!="archived")
                for(auto raw:item[prediction?"outcomes":"choices"].toArray()){
                    if(rows.size()>=10)break;
                    auto row=raw.toObject();
                    rows.append(Object{{"name",row["title"].toString().left(100)},
                        {"amount",qMax(qint64(0),row[prediction?"channel_points":"votes"].toInteger())},
                        {"winner",!winner.isEmpty()&&row["id"]==winner}});
                }
            return {{"voteCard",prediction?"prediction":"poll"},{"title",item["title"].toString().left(140)},
                    {"rows",rows},{"end",kind.endsWith(".end")},{"locked",kind.endsWith(".lock")}};
        }
        if (kind == "channel.channel_points_custom_reward_redemption.add") {
            auto song=item["user_input"].toString().trimmed();
            if(item["broadcaster_user_id"]!=uid || item["status"]!="unfulfilled" )
                return {};
            return {{"localSong",song.left(161)},{"channelId",uid},{"requestId",item["id"]},{"rewardId",item["reward"].toObject()["id"].toString()},{"rewardName",item["reward"].toObject()["title"].toString()},
                    {"viewer",item["user_login"].toString()}};
        }
        if (kind == "channel.chat.message_delete")
            return {{"deleted", item.value("message_id")}};
        if (kind == "channel.chat.clear_user_messages")
            return {{"purged", item.value("target_user_login")}};
        if (kind == "channel.chat.clear")
            return {{"clearChat", true}};
        if (kind == "channel.chat.message") {
            if (!item["channel_points_custom_reward_id"].toString().isEmpty())
                return {};
            QSet<QString> badges;
            for (auto b : item["badges"].toArray())
                badges.insert(b.toObject().value("set_id").toString());
            const auto message = item["message"].toObject();
            auto fragments = message["fragments"].toArray();
            auto text = message["text"].toString();
            QString clean;
            for (auto v : fragments)
                if (v.toObject().value("type") != "emote")
                    clean += v.toObject().value("text").toString();
            return {{"chat", text.left(500)},
                    {"clean", (fragments.isEmpty() ? text : clean).left(500)},
                    {"id", item["message_id"].toString()},
                    {"user", item.value("chatter_user_login")},
                    {"mod", badges.contains("moderator") || badges.contains("broadcaster")},
                    {"sub", badges.contains("subscriber") || badges.contains("founder")},
                    {"vip", badges.contains("vip")}};
        }
        if (kind == "channel.raid")
            return {{"raid", item.value("from_broadcaster_user_login")}};
        if (kind == "channel.subscribe" && item["is_gift"].toBool())
            return {};
        Object labels{{"channel.follow", "follow"},
                      {"channel.subscribe", "sub"},
                      {"channel.subscription.gift", "gift"},
                      {"channel.subscription.message", "resub"},
                      {"channel.cheer", "cheer"}};
        if (!labels.contains(kind))
            return {};
        return {{"kind", labels.value(kind)}, {"amount", item["total"].toInt(item["bits"].toInt(1))}};
    }
    bool music=false,votes=false;
    void subscribe(QString sid) {
        QStringList names{"chat.message", "chat.message_delete", "chat.clear", "chat.clear_user_messages", "follow",
              "subscribe", "subscription.gift", "subscription.message", "cheer", "raid"};
        auto permissions = state["grants"].toArray();
        if(votes&&permissions.contains("channel:read:polls"))names<<"poll.begin"<<"poll.progress"<<"poll.end";
        if(votes&&permissions.contains("channel:read:predictions"))names<<"prediction.begin"<<"prediction.progress"<<"prediction.lock"<<"prediction.end";
        if (music && (permissions.contains("channel:manage:redemptions") || permissions.contains("channel:read:redemptions")))
            names << "channel_points_custom_reward_redemption.add";
        for (const QString &name : names) {
            Object condition{{"broadcaster_user_id", uid}};
            if (name == "follow")
                condition["moderator_user_id"] = uid;
            if (name.startsWith("chat."))
                condition["user_id"] = uid;
            if (name == "raid")
                condition = {{"to_broadcaster_user_id", uid}};
            Object transport{{"method", "websocket"}, {"session_id", sid}};
            try {
                api("eventsub/subscriptions", {},
                    {{"type", "channel." + name},
                     {"version", name == "follow" ? "2" : "1"},
                     {"condition", condition},
                     {"transport", transport}},
                    "POST");
            } catch (const Failure &e) {
                if (name == "chat.message" || (e.status != 400 && e.status != 403))
                    throw;
                output({{"missing", name}});
            }
        }
        output({{"connected", state.value("login")}, {"grants", state.value("grants")}});
    }
};
#ifdef Q_OS_WIN
struct Socket {
    HINTERNET session = nullptr, connection = nullptr, socket = nullptr;
    ~Socket() {
        if (socket)
            WinHttpCloseHandle(socket);
        if (connection)
            WinHttpCloseHandle(connection);
        if (session)
            WinHttpCloseHandle(session);
    }
    Object receive() {
        Bytes data;
        for (;;) {
            char chunk[16384];
            DWORD count = 0;
            WINHTTP_WEB_SOCKET_BUFFER_TYPE type{};
            require(WinHttpWebSocketReceive(socket, chunk, sizeof chunk, &count, &type) == NO_ERROR,
                    "network");
            require(type == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE ||
                    type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE);
            data.append(chunk, count);
            require(data.size() <= 1048576);
            if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE)
                break;
        }
        auto obj = QJsonDocument::fromJson(data).object();
        require(!obj.isEmpty());
        return obj;
    }
    QString open(QUrl url) {
        require(url.isValid() && url.scheme() == "wss" && url.host() == "eventsub.wss.twitch.tv" &&
                url.port(443) == 443 && url.userInfo().isEmpty());
        session = WinHttpOpen(L"KR4V3R-Studio", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
        require(session && WinHttpSetTimeouts(session, 12000, 12000, 12000, 25000), "network");
        connection = WinHttpConnect(session, L"eventsub.wss.twitch.tv", 443, 0);
        require(connection != nullptr);
        auto resource = url.toString(QUrl::RemoveScheme | QUrl::RemoveAuthority | QUrl::RemoveFragment |
                                     QUrl::FullyEncoded)
                            .toStdWString();
        auto req = WinHttpOpenRequest(connection, L"GET", resource.c_str(), nullptr, nullptr, nullptr,
                                      WINHTTP_FLAG_SECURE);
        require(req != nullptr);
        auto cleanup = qScopeGuard([&] { WinHttpCloseHandle(req); });
        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        require(WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy) &&
                    WinHttpSetOption(req, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) &&
                    WinHttpSendRequest(req, nullptr, 0, nullptr, 0, 0, 0) &&
                    WinHttpReceiveResponse(req, nullptr),
                "network");
        socket = WinHttpWebSocketCompleteUpgrade(req, 0);
        require(socket != nullptr, "network");
        auto hello = receive();
        require(hello.value("metadata").toObject().value("message_type") == "session_welcome");
        auto sid = hello.value("payload").toObject().value("session").toObject().value("id").toString();
        require(!sid.isEmpty());
        return sid;
    }
};
// Blocking WinHTTP receives run off the Qt thread. Only the Qt thread accesses the token.
struct Inbox {
    QMutex mutex;
    QWaitCondition pending;
    QQueue<QPair<bool, Object>> queue;
    std::atomic_bool reconnect{false};
    void put(bool command, Object obj) {
        QMutexLocker lock(&mutex);
        while (queue.size() >= 256)
            pending.wait(&mutex);
        queue.enqueue({command, obj});
        pending.wakeAll();
    }
    void events() {
        for (;;) {
            reconnect = false;
            try {
                auto ws = std::make_unique<Socket>();
                auto sid = ws->open(QUrl("wss://eventsub.wss.twitch.tv/ws"));
                put(false, {{"subscribe", sid}});
                while (!reconnect) {
                    auto packet = ws->receive();
                    auto kind = packet.value("metadata").toObject().value("message_type").toString();
                    if (kind == "session_reconnect") {
                        auto next = std::make_unique<Socket>();
                        next->open(QUrl(packet.value("payload")
                                            .toObject()
                                            .value("session")
                                            .toObject()
                                            .value("reconnect_url")
                                            .toString()));
                        ws = std::move(next);
                    } else if (kind == "notification")
                        put(false, packet);
                    else if (kind == "revocation")
                        break;
                }
            } catch (const Failure &) {
            }
            put(false, {{"lost", true}});
            QThread::sleep(10);
        }
    }
};
[[noreturn]] inline void automate(Session &s) {
    static auto *box = new Inbox;
    std::thread([] { box->events(); }).detach();
    std::thread([] {
        std::string line;
        while (std::getline(std::cin, line)) {
            if (line.size() > 65536)
                continue;
            auto obj = QJsonDocument::fromJson(Bytes::fromStdString(line)).object();
            if (!obj.isEmpty())
                box->put(true, obj);
        }
        std::_Exit(0);
    }).detach();
    QElapsedTimer clock;
    clock.start();
    bool online = false;
    for (;;) {
        if (clock.elapsed() >= 3300000) {
            try {
                s.validate(false, true);
                clock.restart();
            } catch (const Failure &) {
                output({{"error", "account"}});
                std::_Exit(1);
            }
        }
        QMutexLocker lock(&box->mutex);
        if (box->queue.isEmpty())
            box->pending.wait(&box->mutex, 1000);
        if (box->queue.isEmpty())
            continue;
        auto pair = box->queue.dequeue();
        box->pending.wakeAll();
        lock.unlock();
        auto msg = pair.second;
        if (pair.first) {
            if (msg["op"] == "logout") {
                try {
                    s.logout();
                } catch (const Failure &) {
                    output({{"revokeFailed", true}});
                }
                std::_Exit(0);
            }
            if (online)
                output(s.action(msg));
        } else if (msg.contains("subscribe")) {
            try {
                s.subscribe(msg["subscribe"].toString());
                online = true;
            } catch (const Failure &) {
                box->reconnect = true;
                online = false;
                output({{"disconnected", true}});
            }
        } else if (msg.contains("lost")) {
            online = false;
            output({{"disconnected", true}});
        } else if (online) {
            auto ev = s.event(msg);
            if (!ev.isEmpty())
                output(ev);
        }
    }
}
#endif
inline void run(QStringList args) {
    Session s;
    s.votes=args.contains("--votes");
    s.music=args.contains("--music");
    s.automation = args.value(0) == "automation";
    auto op = args.value(1), slot = args.value(2);
    require(s.automation ? matches(op, "login|extended|resume")
                         : (matches(slot, "[a-f0-9]{32}") && matches(op, "stream|validate|login|logout")),
            "account");
    s.path = root + "/config/twitch-broadcast/" + (s.automation ? "automation" : slot) + ".bin";
    s.client = s.automation ? "hqdrqrfpns9xf36wmmtau0r95eyg89" : args.value(3);
    bool fresh = op == "login" || op == "extended";
    if (fresh) {
        require(matches(s.client, "[a-zA-Z0-9]{10,64}"), "account");
        s.login(s.automation ? scopes + (s.votes ? QString(" channel:read:polls channel:read:predictions") : QString()) + (op == "extended" ? extended : args.contains("--manage-music") ? QString(" channel:manage:redemptions") : s.music ? QString(" channel:read:redemptions") : QString())
                             : QString("channel:read:stream_key"));
    } else {
        try {
            s.state = QJsonDocument::fromJson(protect(readFile(s.path), true)).object();
        } catch (const Failure &) {
            if (op == "logout")
                QFile::remove(s.path);
            throw Failure{"account"};
        }
        if (!s.automation)
            s.client = s.state["client"].toString();
        if (op == "logout") {
            s.logout();
            output({{"done", true}});
            return;
        }
    }
    s.validate(fresh, s.automation || op == "stream");
    if (s.automation) {
#ifdef Q_OS_WIN
        automate(s);
#else
        throw Failure{"unsupported"};
#endif
    } else if (fresh)
        output({{"login", s.state.value("login")}});
    else if (op == "stream") {
        auto key = Session::first(s.api("streams/key", {{"broadcaster_id", s.uid}}))["stream_key"].toString();
        require(matches(key, "[ -~]{1,512}"), "account");
        output({{"key", key}});
    } else
        output({{"valid", true}});
}
inline void test() {
    Session s;
    s.uid = "1";
    auto event = [&](QString name, QString id, Object payload = Object{}) {
        return s.event({{"metadata", Object{{"message_id", id}, {"subscription_type", "channel." + name}}},
                        {"payload", Object{{"event", payload}}}});
    };
    Object request{{"broadcaster_user_id","1"},{"status","unfulfilled"},{"user_input"," Test "},{"reward",Object{{"title","Song"}}}};
    QString redemption="channel_points_custom_reward_redemption.add";
    require(event(redemption,"a",request)["localSong"]=="Test" && event(redemption,"a",request).isEmpty());
    request["broadcaster_user_id"]="2";
    require(event(redemption,"b",request).isEmpty());
    require(event("follow", "1")["kind"] == "follow" && event("follow", "1").isEmpty());
    require(event("subscribe", "2", {{"is_gift", true}}).isEmpty());
    require(event("subscription.gift", "3", {{"total", 5}})["amount"].toInt() == 5);
    require(event("chat.message", "4", {{"channel_points_custom_reward_id", "x"}}).isEmpty());
    require(event("chat.message", "5", {{"source_broadcaster_user_id", "2"}}).isEmpty());
    require(event("chat.message", "6", {{"message", Object{{"text", "!!! hello"}}}})["clean"] == "!!! hello");
    require(event("chat.message_delete", "7", {{"message_id", "abc"}})["deleted"] == "abc");
    require(event("chat.clear_user_messages", "8", {{"target_user_login", "viewer"}})["purged"] == "viewer");
    s.votes=true;
    Object poll{{"broadcaster_user_id","1"},{"choices",Array{Object{{"title","A"},{"votes",17}}}}};
    require(event("poll.progress","p1",poll)["rows"].toArray().first().toObject()["amount"].toInt()==17);
    poll["broadcaster_user_id"]="2";require(event("poll.end","p2",poll).isEmpty());
    Object outcome{{"id","yes"},{"title","Yes"},{"channel_points",812}};
    auto card=event("prediction.end","p3",{{"broadcaster_user_id","1"},{"outcomes",Array{outcome}},{"winning_outcome_id","yes"}});
    require(card["end"].toBool()&&card["rows"].toArray().first().toObject()["winner"].toBool());
    Object last;
    int count = 0;
    s.mock = [&](QString, Object, Object body, Bytes) {
        last = body;
        count++;
        return Object{
            {"data",
             Array{Object{{"slow_mode", false}, {"is_paused", false}, {"id", "9"}, {"game_id", "123"}}}}};
    };
    s.action({{"op", "chatMode"}, {"mode", "slow"}, {"seconds", 999}});
    require(last["slow_mode_wait_time"].toInt() == 120 && last["slow_mode"].toBool());
    s.action({{"op", "reward"}, {"choice", "pause"}, {"rewardId", "9"}});
    require(last["is_paused"].toBool());
    require(s.action({{"op", "ad"}, {"length", 31}})["failed"] == "ad");
    require(s.action({{"op", "clearChat"}, {"created", 1}})["failed"] == "clearChat" && count == 4);
    s.action({{"op", "category"}, {"title", "Game"}});
    require(last["game_id"] == "9" && s.previous == "123");
    s.action({{"op", "clip"}, {"duration", 90}});
    require(count == 8);
    Object settle{{"op","musicSettle"},{"channelId","1"},{"requestId","abc"},{"rewardId","9"},{"refund",true}};
    require(s.action(settle)["failed"]=="musicSettle"&&count==8);
    s.music=true;s.state["grants"]=Array{"channel:manage:redemptions"};
    s.mock=[&](QString route,Object query,Object body,Bytes method){
        require(query["broadcaster_id"]=="1");
        if(method=="POST"){
            require(route=="channel_points/custom_rewards"&&body["is_user_input_required"].toBool()&&body["cost"].toInt()==50);
            return Object{{"data",Array{Object{{"id","9"}}}}};
        }
        require(method=="PATCH"&&route.endsWith("/redemptions")&&query["id"]=="abc"&&query["reward_id"]=="9");
        last=body;
        return Object{{"data",Array{Object{{"id","abc"},{"status",body["status"]}}}}};
    };
    require(s.action({{"op","musicCreate"},{"text","Song"},{"cost",50}})["rewardId"]=="9");
    require(s.action(settle)["done"]=="musicSettle"&&last["status"]=="CANCELED");
    settle["refund"]=false;
    require(s.action(settle)["done"]=="musicSettle"&&last["status"]=="FULFILLED");
    settle["channelId"]="2";require(s.action(settle)["failed"]=="musicSettle");
#ifdef Q_OS_WIN
    require(protect(protect("fixture", false), true) == "fixture");
#endif
}
} // namespace Twitch
