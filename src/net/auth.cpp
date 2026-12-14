/**
 * @file net/auth.cpp
 * @brief Login.
 */
#include "common.hpp"
#include "core/config.hpp"
#include "net/api.hpp"
#include "net/auth.hpp"

namespace hal {

std::optional<std::string> me() {
    try {
        json j = api("query { me { userId username isAnonymous } }");
        auto& m = j["data"]["me"];
        if (m.is_object()) {
            std::string name = m.value("username", "");
            setConfigKey("username", name);
            return name;
        }
    } catch (...) {}
    return std::nullopt;
}

static bool openUrl(const std::string& url) {
    for (const char* cmd : {"termux-open-url", "xdg-open", "open"}) {
        pid_t pid = fork();
        if (pid == 0) {
            freopen("/dev/null", "w", stderr);
            execlp(cmd, cmd, url.c_str(), (char*)nullptr);
            _exit(127);
        }
        int st = 0;
        if (pid > 0 && waitpid(pid, &st, 0) > 0 &&
            WIFEXITED(st) && WEXITSTATUS(st) == 0) return true;
    }
    return false;
}

int login() {
    if (!getToken().empty()) {
        if (auto u = me()) {
            std::cout << "Already logged in as " << *u << ".\n";
            return 0;
        }
        std::cerr << "warning: saved token expired, logging in again\n";
    }

    json r = api("mutation { startCLILogin { pollToken url } }");
    std::string pollToken = r["data"]["startCLILogin"]["pollToken"];
    std::string url = r["data"]["startCLILogin"]["url"];

    std::cerr << "To authorize hal, open this URL:\n\n\t" << url << "\n\n";
    openUrl(url);

    for (int i = 0; i < 600; i++) {  // 10 minute cap
        std::this_thread::sleep_for(std::chrono::seconds(1));
        try {
            json p = api(
                "query($pollToken: String!) { pollForCLILogin(pollToken: $pollToken)"
                " { userId username token isAnonymous } }",
                {{"pollToken", pollToken}});
            auto& u = p["data"]["pollForCLILogin"];
            if (u.is_object() && u.contains("token") && u["token"].is_string()) {
                setToken(u["token"]);
                setConfigKey("username", u.value("username", ""));
                std::cout << "Logged in as " << u.value("username", "") << ".\n";
                return 0;
            }
        } catch (...) {}  // not ready yet, keep polling
    }
    std::cerr << "fatal: Authentication failed: login timed out\n";
    return 1;
}

}  // namespace hal
