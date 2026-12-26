#ifdef _WIN32
    // Process-only setting, read before CEF initializes. Never change Windows Internet Settings.
    if (command_line->GetSwitchValue("type").empty() &&
        !command_line->HasSwitch("no-proxy-server") &&
        !command_line->HasSwitch("proxy-server") &&
        !command_line->HasSwitch("proxy-pac-url")) {
        char studioPac[1024] = {};
        const DWORD length = GetEnvironmentVariableA("KR4V3R_STUDIO_PAC", studioPac, 1024);
        if (length > 0 && length < 1024) {
            command_line->AppendSwitchWithValue("proxy-pac-url", std::string(studioPac, length));
        }
    }
#endif
