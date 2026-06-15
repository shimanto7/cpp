#include "config.h"
#include <fstream>
#include <stdexcept>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

AgentConfig Config::load(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open())
        throw std::runtime_error("Cannot open config file: " + path);

    json j;
    f >> j;

    AgentConfig cfg;

    if (j.contains("credentials")) {
        auto& c = j["credentials"];
        cfg.creds.username     = c.value("username",     "");
        cfg.creds.password     = c.value("password",     "");
        cfg.creds.device_token = c.value("device_token", "");
        cfg.creds.client_id    = c.value("client_id",    cfg.creds.client_id);
    }

    if (j.contains("risk")) {
        auto& r = j["risk"];
        cfg.risk.max_position_pct    = r.value("max_position_pct",    0.10);
        cfg.risk.stop_loss_pct       = r.value("stop_loss_pct",       0.05);
        cfg.risk.take_profit_pct     = r.value("take_profit_pct",     0.15);
        cfg.risk.daily_loss_limit    = r.value("daily_loss_limit",    0.02);
        cfg.risk.max_open_positions  = r.value("max_open_positions",  5);
    }

    if (j.contains("strategy")) {
        auto& s = j["strategy"];
        cfg.strategy.name          = s.value("name",          "moving_average");
        cfg.strategy.short_window  = s.value("short_window",  10);
        cfg.strategy.long_window   = s.value("long_window",   30);
        cfg.strategy.rsi_period    = s.value("rsi_period",    14);
        cfg.strategy.rsi_oversold  = s.value("rsi_oversold",  30.0);
        cfg.strategy.rsi_overbought= s.value("rsi_overbought",70.0);
    }

    if (j.contains("watchlist"))
        cfg.watchlist = j["watchlist"].get<std::vector<std::string>>();

    cfg.poll_interval_secs = j.value("poll_interval_secs", 60);
    cfg.paper_trading      = j.value("paper_trading",      true);
    cfg.auto_start         = j.value("auto_start",         false);
    cfg.log_file           = j.value("log_file",           "agent.log");

    return cfg;
}

void Config::save(const AgentConfig& cfg, const std::string& path) {
    json j;
    j["credentials"]["username"]     = cfg.creds.username;
    j["credentials"]["password"]     = "";  // never persist password
    j["credentials"]["device_token"] = cfg.creds.device_token;
    j["credentials"]["client_id"]    = cfg.creds.client_id;

    j["risk"]["max_position_pct"]   = cfg.risk.max_position_pct;
    j["risk"]["stop_loss_pct"]      = cfg.risk.stop_loss_pct;
    j["risk"]["take_profit_pct"]    = cfg.risk.take_profit_pct;
    j["risk"]["daily_loss_limit"]   = cfg.risk.daily_loss_limit;
    j["risk"]["max_open_positions"] = cfg.risk.max_open_positions;

    j["strategy"]["name"]           = cfg.strategy.name;
    j["strategy"]["short_window"]   = cfg.strategy.short_window;
    j["strategy"]["long_window"]    = cfg.strategy.long_window;
    j["strategy"]["rsi_period"]     = cfg.strategy.rsi_period;
    j["strategy"]["rsi_oversold"]   = cfg.strategy.rsi_oversold;
    j["strategy"]["rsi_overbought"] = cfg.strategy.rsi_overbought;

    j["watchlist"]          = cfg.watchlist;
    j["poll_interval_secs"] = cfg.poll_interval_secs;
    j["paper_trading"]      = cfg.paper_trading;
    j["auto_start"]         = cfg.auto_start;
    j["log_file"]           = cfg.log_file;

    std::ofstream f(path);
    f << j.dump(4);
}
