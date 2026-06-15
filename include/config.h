#pragma once
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct RobinhoodCredentials {
    std::string username;
    std::string password;
    std::string device_token;   // stable UUID per device
    std::string client_id = "c82SH0WZOsabOXGP2sxqcj34FxkvfnWRZBKlBjFS";
};

struct RiskConfig {
    double max_position_pct   = 0.10;  // max % of portfolio per position
    double stop_loss_pct      = 0.05;  // auto stop-loss 5% below entry
    double take_profit_pct    = 0.15;  // auto take-profit 15% above entry
    double daily_loss_limit   = 0.02;  // halt trading if daily loss > 2%
    int    max_open_positions = 5;
};

struct StrategyConfig {
    std::string name = "moving_average";
    // Moving average params
    int    short_window  = 10;
    int    long_window   = 30;
    // RSI params
    int    rsi_period    = 14;
    double rsi_oversold  = 30.0;
    double rsi_overbought= 70.0;
};

struct AgentConfig {
    RobinhoodCredentials creds;
    RiskConfig           risk;
    StrategyConfig       strategy;
    std::vector<std::string> watchlist;
    int    poll_interval_secs = 60;     // how often to check market
    bool   paper_trading      = true;   // SAFE DEFAULT: no real orders
    bool   auto_start         = false;  // require manual start
    std::string log_file      = "agent.log";
};

class Config {
public:
    static AgentConfig load(const std::string& path);
    static void        save(const AgentConfig& cfg, const std::string& path);
};
