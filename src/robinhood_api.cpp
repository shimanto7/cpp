#include "robinhood_api.h"
#include "logger.h"
#include <stdexcept>
#include <sstream>

using json = nlohmann::json;

const std::string RobinhoodAPI::BASE_URL = "https://api.robinhood.com";

RobinhoodAPI::RobinhoodAPI(std::shared_ptr<HttpClient> client)
    : client_(std::move(client)) {}

void RobinhoodAPI::set_token(const std::string& access_token) {
    client_->set_auth_token(access_token);
}

// ---- Auth ----------------------------------------------------------------

AuthResult RobinhoodAPI::login(const std::string& username,
                                const std::string& password,
                                const std::string& device_token,
                                const std::string& client_id) {
    json body = {
        {"username",       username},
        {"password",       password},
        {"grant_type",     "password"},
        {"client_id",      client_id},
        {"expires_in",     86400},
        {"scope",          "internal"},
        {"challenge_type", "sms"},
        {"device_token",   device_token}
    };

    auto resp = client_->post(BASE_URL + "/oauth2/token/", body.dump());
    AuthResult result;

    if (resp.status_code == 0) {
        throw std::runtime_error("Network error contacting Robinhood");
    }

    json j = json::parse(resp.body, nullptr, false);
    if (j.is_discarded()) {
        throw std::runtime_error("Invalid JSON from auth endpoint: " + resp.body);
    }

    if (resp.status_code == 200) {
        result.access_token  = j.value("access_token",  "");
        result.refresh_token = j.value("refresh_token", "");
        result.expires_in    = j.value("expires_in",    0);
    } else if (resp.status_code == 400) {
        if (j.value("mfa_required", false)) {
            result.mfa_required = true;
            result.mfa_token    = j.value("mfa_token", "");
        } else if (j.contains("challenge")) {
            result.challenge_required = true;
            result.challenge_id   = j["challenge"].value("id",   "");
            result.challenge_type = j["challenge"].value("type", "");
        } else {
            std::string detail = j.value("detail", resp.body);
            throw std::runtime_error("Auth failed: " + detail);
        }
    } else {
        throw std::runtime_error("Auth HTTP " + std::to_string(resp.status_code)
                                 + ": " + resp.body);
    }

    return result;
}

AuthResult RobinhoodAPI::submit_mfa(const std::string& mfa_code,
                                     const std::string& mfa_token,
                                     const std::string& username,
                                     const std::string& password,
                                     const std::string& device_token,
                                     const std::string& client_id) {
    json body = {
        {"username",       username},
        {"password",       password},
        {"grant_type",     "password"},
        {"client_id",      client_id},
        {"expires_in",     86400},
        {"scope",          "internal"},
        {"challenge_type", "sms"},
        {"device_token",   device_token},
        {"mfa_code",       mfa_code},
        {"mfa_token",      mfa_token}
    };

    auto resp = client_->post(BASE_URL + "/oauth2/token/", body.dump());
    AuthResult result;

    if (!resp.ok()) {
        json j = json::parse(resp.body, nullptr, false);
        std::string detail = j.is_object() ? j.value("detail", resp.body) : resp.body;
        throw std::runtime_error("MFA failed: " + detail);
    }

    json j = json::parse(resp.body);
    result.access_token  = j.value("access_token",  "");
    result.refresh_token = j.value("refresh_token", "");
    result.expires_in    = j.value("expires_in",    0);
    return result;
}

AuthResult RobinhoodAPI::refresh_token(const std::string& refresh_tok,
                                        const std::string& client_id) {
    json body = {
        {"grant_type",    "refresh_token"},
        {"refresh_token", refresh_tok},
        {"client_id",     client_id},
        {"expires_in",    86400},
        {"scope",         "internal"}
    };

    auto resp = client_->post(BASE_URL + "/oauth2/token/", body.dump());
    if (!resp.ok()) {
        throw std::runtime_error("Token refresh failed: " + resp.body);
    }

    json j = json::parse(resp.body);
    AuthResult result;
    result.access_token  = j.value("access_token",  "");
    result.refresh_token = j.value("refresh_token", "");
    result.expires_in    = j.value("expires_in",    0);
    return result;
}

// ---- Account -------------------------------------------------------------

json RobinhoodAPI::get_accounts() {
    auto resp = client_->get(BASE_URL + "/accounts/");
    if (!resp.ok()) throw std::runtime_error("get_accounts failed: " + resp.body);
    return json::parse(resp.body);
}

json RobinhoodAPI::get_portfolio(const std::string& account_number) {
    auto resp = client_->get(BASE_URL + "/portfolios/" + account_number + "/");
    if (!resp.ok()) throw std::runtime_error("get_portfolio failed: " + resp.body);
    return json::parse(resp.body);
}

json RobinhoodAPI::get_positions(const std::string& account_number) {
    auto resp = client_->get(BASE_URL + "/positions/",
                             {{"account", BASE_URL + "/accounts/" + account_number + "/"},
                              {"nonzero", "true"}});
    if (!resp.ok()) throw std::runtime_error("get_positions failed: " + resp.body);
    return json::parse(resp.body);
}

// ---- Market Data ---------------------------------------------------------

json RobinhoodAPI::get_quotes(const std::vector<std::string>& symbols) {
    std::string syms;
    for (size_t i = 0; i < symbols.size(); ++i) {
        if (i) syms += ",";
        syms += symbols[i];
    }
    auto resp = client_->get(BASE_URL + "/quotes/", {{"symbols", syms}});
    if (!resp.ok()) throw std::runtime_error("get_quotes failed: " + resp.body);
    return json::parse(resp.body);
}

json RobinhoodAPI::get_quote(const std::string& symbol) {
    auto resp = client_->get(BASE_URL + "/quotes/" + symbol + "/");
    if (!resp.ok()) throw std::runtime_error("get_quote failed: " + resp.body);
    return json::parse(resp.body);
}

json RobinhoodAPI::get_historicals(const std::string& symbol,
                                    const std::string& interval,
                                    const std::string& span) {
    auto resp = client_->get(
        BASE_URL + "/marketdata/historicals/" + symbol + "/",
        {{"interval", interval}, {"span", span}, {"bounds", "regular"}});
    if (!resp.ok()) throw std::runtime_error("get_historicals failed: " + resp.body);
    return json::parse(resp.body);
}

// ---- Orders --------------------------------------------------------------

json RobinhoodAPI::get_orders() {
    auto resp = client_->get(BASE_URL + "/orders/");
    if (!resp.ok()) throw std::runtime_error("get_orders failed: " + resp.body);
    return json::parse(resp.body);
}

json RobinhoodAPI::get_order(const std::string& order_id) {
    auto resp = client_->get(BASE_URL + "/orders/" + order_id + "/");
    if (!resp.ok()) throw std::runtime_error("get_order failed: " + resp.body);
    return json::parse(resp.body);
}

json RobinhoodAPI::place_order(const std::string& account_url,
                                const std::string& instrument_url,
                                const std::string& symbol,
                                const std::string& side,
                                const std::string& type,
                                double             quantity,
                                double             price,
                                const std::string& time_in_force) {
    json body = {
        {"account",       account_url},
        {"instrument",    instrument_url},
        {"symbol",        symbol},
        {"side",          side},
        {"type",          type},
        {"quantity",      quantity},
        {"time_in_force", time_in_force},
        {"trigger",       "immediate"}
    };

    if (type == "limit" && price > 0.0)
        body["price"] = price;

    auto resp = client_->post(BASE_URL + "/orders/", body.dump());
    if (!resp.ok()) throw std::runtime_error("place_order failed: " + resp.body);
    return json::parse(resp.body);
}

json RobinhoodAPI::cancel_order(const std::string& order_id) {
    auto resp = client_->post(BASE_URL + "/orders/" + order_id + "/cancel/", "{}");
    if (!resp.ok()) throw std::runtime_error("cancel_order failed: " + resp.body);
    json j = json::parse(resp.body, nullptr, false);
    return j.is_discarded() ? json::object() : j;
}

// ---- Instruments ---------------------------------------------------------

json RobinhoodAPI::get_instrument_by_symbol(const std::string& symbol) {
    auto resp = client_->get(BASE_URL + "/instruments/", {{"symbol", symbol}});
    if (!resp.ok()) throw std::runtime_error("get_instrument failed: " + resp.body);
    return json::parse(resp.body);
}
