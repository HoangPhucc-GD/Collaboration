#include "Net.hpp"
#include "Account.hpp"
#include "Text.hpp"
#include "Ui.hpp"

#include <dankmeme.argon/argon.hpp>

#include <algorithm>

namespace net {
    namespace {
        struct State {
            std::string session;
            std::string server;   // the address that gave out this session
            std::string username;
        };

        State& state() {
            // never deleted on purpose: avoids destruction-order crashes on exit
            static auto* instance = new State();
            return *instance;
        }

        std::string trimmed(std::string value) {
            auto const first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) return {};
            auto const last = value.find_last_not_of(" \t\r\n");
            return value.substr(first, last - first + 1);
        }

        bool startsWith(std::string const& value, char const* prefix) {
            return value.rfind(prefix, 0) == 0;
        }

        // The web library reports a failed connection as a NEGATIVE number: the error
        // code of libcurl (for example -7 means "could not connect").
        std::string networkError(int code) {
            switch (-code) {
                case 6: return "Could not find that server address.";
                case 7: return "Could not connect. Is the server running?";
                case 28: return "The server took too long to answer.";
                case 35: case 51: case 58: case 60: case 77:
                    return "The secure connection failed.";
                default: return "Could not reach the server (error " + std::to_string(-code) + ").";
            }
        }

        Reply toReply(web::WebResponse& response, bool usedSession) {
            Reply reply;
            reply.code = response.code();
            auto json = response.json();
            bool const hasJson = json.isOk();
            matjson::Value body;
            if (hasJson) body = std::move(json).unwrap();

            if (response.ok()) {
                if (hasJson) {
                    reply.ok = true;
                    reply.json = std::move(body);
                }
                else {
                    reply.error = "The server sent an answer that can't be read.";
                }
                return reply;
            }

            // the server explains a refusal with {"error": "..."}
            if (hasJson) {
                if (auto message = stringField(body, "error")) {
                    reply.error = text::clean(*message, 80);
                }
            }
            if (reply.error.empty()) {
                reply.error = reply.code <= 0
                    ? networkError(reply.code)
                    : "The server answered with error " + std::to_string(reply.code) + ".";
            }
            // the session ended (or the server forgot it): sign in again next time
            if (reply.code == 401 && usedSession) state().session.clear();
            return reply;
        }

        void send(
            Holder& holder, std::string const& path, matjson::Value const& body,
            bool useSession, ReplyFn done
        ) {
            // even if some window forgot to check, nothing leaves the device while this is off
            if (!onlineEnabled()) {
                Reply reply;
                reply.error = "Online features are turned off in the mod settings.";
                done(std::move(reply));
                return;
            }
            auto const url = serverUrl();
            if (!serverUrlLooksValid(url)) {
                Reply reply;
                reply.error = "No server address. Set it in the mod settings.";
                done(std::move(reply));
                return;
            }
            web::WebRequest request;
            request.userAgent("Collaboration-mod");
            if (useSession) request.header("Authorization", "Bearer " + state().session);
            request.bodyJSON(body);
            holder.spawn(
                request.post(url + path, Mod::get()),
                [done = std::move(done), useSession](web::WebResponse response) {
                    done(toReply(response, useSession));
                }
            );
        }
    }

    // ------------------------------------------------------------- settings
    bool onlineEnabled() {
        return Mod::get()->getSettingValue<bool>("online-enabled");
    }

    std::string serverUrl() {
        auto url = trimmed(Mod::get()->getSettingValue<std::string>("server-url"));
        while (!url.empty() && url.back() == '/') url.pop_back();
        return url;
    }

    bool serverUrlLooksValid(std::string const& url) {
        if (url.size() < 9 || url.size() > 200) return false;
        if (!startsWith(url, "https://") && !startsWith(url, "http://")) return false;
        return std::all_of(url.begin(), url.end(), [](unsigned char c) { return c > 32 && c < 127; });
    }

    bool isEncrypted(std::string const& url) {
        return startsWith(url, "https://") || startsWith(url, "http://localhost") ||
               startsWith(url, "http://127.0.0.1") || startsWith(url, "http://[::1]");
    }

    bool hasConsent() {
        auto const url = serverUrl();
        return !url.empty() && Mod::get()->getSavedValue<std::string>("consent-server") == url;
    }

    void giveConsent() {
        Mod::get()->setSavedValue<std::string>("consent-server", serverUrl());
        (void)Mod::get()->saveData();
    }

    void forgetConsent() {
        Mod::get()->setSavedValue<std::string>("consent-server", "");
        (void)Mod::get()->saveData();
    }

    // -------------------------------------------------------------- sign-in
    bool signedIn() {
        // A session belongs to one server. If the address was changed, it must never be
        // sent to the new server, so it counts as "not signed in".
        return onlineEnabled() && !state().session.empty() && state().server == serverUrl();
    }

    std::string username() {
        return state().username;
    }

    void signOut() {
        state().session.clear();
        state().server.clear();
        state().username.clear();
    }

    void ensureSignedIn(Tasks& tasks, std::function<void(bool, std::string)> next) {
        if (!onlineEnabled()) {
            next(false, "Online features are turned off in the mod settings.");
            return;
        }
        if (signedIn()) {
            next(true, "");
            return;
        }
        if (!serverUrlLooksValid(serverUrl())) {
            next(false, "No server address. Set it in the mod settings.");
            return;
        }
        if (!hasConsent()) {
            next(false, "You have not agreed to connect yet.");
            return;
        }
        auto const account = currentAccount();
        if (!account.loggedIn()) {
            next(false, "Log in to your GD account first.");
            return;
        }
        auto const url = serverUrl();

        // Step 1: Argon proves who the player is (no password is involved).
        // `tasks` belongs to the popup, which cancels everything if it is closed.
        tasks.argon.spawn(
            argon::startAuth(),
            [&tasks, url, next = std::move(next)](Result<std::string> result) mutable {
                if (!result.isOk()) {
                    next(false, "Sign-in failed: " + text::clean(std::move(result).unwrapErr(), 80));
                    return;
                }
                // Step 2: swap the Argon token for a session of this server.
                // Only the token is sent: the server finds out who you are from Argon itself,
                // and never trusts a name or ID that the client could make up.
                // The token is short-lived and is not kept anywhere.
                auto token = std::move(result).unwrap();
                auto body = matjson::makeObject({ { "argon_token", token } });
                send(tasks.web, "/v1/auth", body, false, [url, next = std::move(next)](Reply reply) {
                    if (!reply.ok) {
                        // Argon advises clearing its token when validation fails, so that
                        // the next attempt asks for a fresh one
                        if (reply.code == 401) argon::clearToken();
                        next(false, reply.error);
                        return;
                    }
                    if (serverUrl() != url) { // the setting changed while signing in
                        next(false, "The server address changed. Try again.");
                        return;
                    }
                    auto session = stringField(reply.json, "session");
                    if (!session || session->empty() || session->size() > 200) {
                        next(false, "The server's sign-in answer is not valid.");
                        return;
                    }
                    state().session = *session;
                    state().server = url;
                    state().username = text::clean(stringField(reply.json, "username").value_or(""), 32);
                    next(true, "");
                });
            }
        );
    }

    void ping(Holder& holder, ReplyFn done) {
        Reply refusal;
        if (!onlineEnabled()) {
            refusal.error = "Online features are turned off in the mod settings.";
        }
        else if (!serverUrlLooksValid(serverUrl())) {
            refusal.error = "No server address. Set it in the mod settings.";
        }
        if (!refusal.error.empty()) {
            done(std::move(refusal));
            return;
        }
        web::WebRequest request;
        request.userAgent("Collaboration-mod");
        holder.spawn(
            request.get(serverUrl() + "/v1/status"),
            [done = std::move(done)](web::WebResponse response) {
                done(toReply(response, false));
            }
        );
    }

    void call(Holder& holder, std::string const& path, matjson::Value const& body, ReplyFn done) {
        if (!signedIn()) {
            Reply reply;
            reply.error = "You are not signed in.";
            done(std::move(reply));
            return;
        }
        send(holder, path, body, true, std::move(done));
    }
}
