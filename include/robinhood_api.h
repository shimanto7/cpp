#pragma once
#include "http_client.h"
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <memory>

struct AuthResult {
    std::string access_token;
    std::string refresh_token;
    int         expires_in = 0;
    bool        mfa_required = false;
    std::string mfa_token;
    bool        challenge_required = false;
    std::string challenge_id;
    std::string challenge_type;
};

class RobinhoodAPI {
public:
    explicit RobinhoodAPI(std::shared_ptr<HttpClient> client);

    // --- Authentication ---
    AuthResult login(const std::string& username,
                     const std::string& password,
                     const std::string& device_token,
                     const std::string& client_id);

    AuthResult submit_mfa(const std::string& mfa_code,
                          const std::string& mfa_token,
                          const std::string& username,
                          const std::string& password,
                          const std::string& device_token,
                          const std::string& client_id);

    AuthResult refresh_token(const std::string& refresh_tok,
                             const std::string& client_id);

    void set_token(const std::string& access_token);

    // --- Account ---
    nlohmann::json get_accounts();
    nlohmann::json get_portfolio(const std::string& account_number);
    nlohmann::json get_positions(const std::string& account_number);

    // --- Market Data ---
    nlohmann::json get_quotes(const std::vector<std::string>& symbols);
    nlohmann::json get_quote(const std::string& symbol);
    nlohmann::json get_historicals(const std::string& symbol,
                                   const std::string& interval = "5minute",
                                   const std::string& span     = "day");

    // --- Orders ---
    nlohmann::json get_orders();
    nlohmann::json get_order(const std::string& order_id);
    nlohmann::json place_order(const std::string& account_url,
                               const std::string& instrument_url,
                               const std::string& symbol,
                               const std::string& side,        // "buy" | "sell"
                               const std::string& type,        // "market" | "limit"
                               double             quantity,
                               double             price = 0.0,
                               const std::string& time_in_force = "gfd");
    nlohmann::json cancel_order(const std::string& order_id);

    // --- Instruments ---
    nlohmann::json get_instrument_by_symbol(const std::string& symbol);

private:
    std::shared_ptr<HttpClient> client_;

    static const std::string BASE_URL;
};
