#include "Account.hpp"
#include <Geode/Geode.hpp>
#include <Geode/binding/GJAccountManager.hpp>

using namespace geode::prelude;

Account currentAccount() {
    Account account;
    if (auto manager = GJAccountManager::sharedState()) {
        account.id = manager->m_accountID;
        account.name = std::string(manager->m_username.c_str());
    }
    return account;
}
