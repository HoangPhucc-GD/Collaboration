#pragma once
#include "NetParse.hpp"

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

#include <functional>
#include <string>

// Everything that talks to the collaboration server.
//
// Rules:
//  * nothing is sent before the player has agreed (see hasConsent)
//  * the GD password is never touched: sign-in goes through Argon
//  * the Argon token is sent once to get a session, then forgotten
//  * the session lives in memory only and is never written to disk
//  * a task belongs to the popup that started it, so closing the popup cancels it
namespace net {
    using namespace geode::prelude;

    using Holder = async::TaskHolder<web::WebResponse>;
    using ArgonHolder = async::TaskHolder<Result<std::string>>;

    // everything one popup needs to sign in
    struct Tasks {
        ArgonHolder argon;
        Holder web;
    };

    struct Reply {
        bool ok = false;      // a 2xx answer that holds valid JSON
        int code = 0;         // HTTP status, 0 when there was no answer at all
        std::string error;    // a sentence for the player when !ok
        matjson::Value json;  // the answer when ok
    };
    using ReplyFn = std::function<void(Reply)>;

    // ---- the settings (switch and server address) and the player's consent
    bool onlineEnabled();                             // the "Online features" switch
    std::string serverUrl();                          // trimmed, without a trailing "/"
    bool serverUrlLooksValid(std::string const& url);
    bool isEncrypted(std::string const& url);         // https, or a server on this device
    bool hasConsent();                                // given for the current address
    void giveConsent();
    void forgetConsent();

    // ---- sign-in
    bool signedIn();
    std::string username();
    void signOut();
    // Signs in when needed. Calls next(true, "") when ready, next(false, text) when not.
    // The caller must already have the player's consent.
    void ensureSignedIn(Tasks& tasks, std::function<void(bool, std::string)> next);

    // ---- a connection test: asks the server's open status page.
    // No sign-in and no account data are involved; it only shows whether the address works.
    void ping(Holder& holder, ReplyFn done);

    // ---- calls (POST with a JSON body; the session is added automatically)
    void call(Holder& holder, std::string const& path, matjson::Value const& body, ReplyFn done);
}
