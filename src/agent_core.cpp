#include "agent_core.h"
#include "moving_average_strategy.h"
#include "rsi_strategy.h"
#include "logger.h"
#include <iostream>
#include <stdexcept>
#include <chrono>

AgentCore::AgentCore(const AgentConfig& cfg)
    : cfg_(cfg),
      client_id_(cfg.creds.client_id),
      http_(std::make_shared<HttpClient>()),
      api_(std::make_shared<RobinhoodAPI>(http_)) {}

std::string AgentCore::state_str() const {
    switch (state_.load()) {
        case AgentState::STOPPED:         return "STOPPED";
        case AgentState::AUTHENTICATING:  return "AUTHENTICATING";
        case AgentState::RUNNING:         return "RUNNING";
        case AgentState::PAUSED:          return "PAUSED";
        case AgentState::HALTED:          return "HALTED";
    }
    return "UNKNOWN";
}

bool AgentCore::authenticate() {
    state_ = AgentState::AUTHENTICATING;
    LOG_INFO("Authenticating as " + cfg_.creds.username + " ...");

    try {
        auto result = api_->login(cfg_.creds.username, cfg_.creds.password,
                                   cfg_.creds.device_token, cfg_.creds.client_id);

        if (result.mfa_required) {
            std::cout << "MFA required (" << result.mfa_token << "). Enter code: ";
            std::string code;
            std::getline(std::cin, code);

            result = api_->submit_mfa(code, result.mfa_token,
                                       cfg_.creds.username, cfg_.creds.password,
                                       cfg_.creds.device_token, cfg_.creds.client_id);
        }

        if (result.access_token.empty()) {
            LOG_ERROR("Authentication returned empty token");
            return false;
        }

        api_->set_token(result.access_token);
        refresh_token_ = result.refresh_token;
        LOG_INFO("Authentication successful");
        return true;

    } catch (const std::exception& e) {
        LOG_ERROR("Authentication failed: " + std::string(e.what()));
        return false;
    }
}

void AgentCore::start() {
    if (state_ != AgentState::STOPPED && state_ != AgentState::AUTHENTICATING) {
        LOG_WARN("Agent already running");
        return;
    }

    // Build subsystems
    account_ = std::make_shared<Account>(api_);
    market_  = std::make_shared<MarketData>(api_);
    orders_  = std::make_shared<OrderManager>(api_, account_, cfg_.paper_trading);
    risk_    = std::make_shared<RiskManager>(cfg_.risk, account_);

    // Pick strategy
    std::shared_ptr<Strategy> strat;
    if (cfg_.strategy.name == "rsi") {
        strat = std::make_shared<RSIStrategy>(
            cfg_.strategy.rsi_period,
            cfg_.strategy.rsi_oversold,
            cfg_.strategy.rsi_overbought);
    } else {
        strat = std::make_shared<MovingAverageStrategy>(
            cfg_.strategy.short_window,
            cfg_.strategy.long_window);
    }
    LOG_INFO("Strategy: " + strat->name());

    engine_ = std::make_shared<DecisionEngine>(strat, risk_, orders_, account_, market_);

    if (cfg_.paper_trading)
        LOG_INFO("*** PAPER TRADING MODE — no real orders will be placed ***");
    else
        LOG_WARN("*** LIVE TRADING MODE ENABLED ***");

    state_ = AgentState::RUNNING;
    loop_thread_ = std::thread(&AgentCore::loop, this);
}

void AgentCore::pause() {
    if (state_ == AgentState::RUNNING) {
        state_ = AgentState::PAUSED;
        LOG_INFO("Agent paused by user");
    }
}

void AgentCore::resume() {
    if (state_ == AgentState::PAUSED) {
        state_ = AgentState::RUNNING;
        LOG_INFO("Agent resumed by user");
    }
}

void AgentCore::stop() {
    LOG_INFO("Agent stopping...");
    state_ = AgentState::STOPPED;
    if (loop_thread_.joinable()) loop_thread_.join();
    LOG_INFO("Agent stopped");
}

void AgentCore::force_close_all() {
    LOG_WARN("FORCE CLOSE ALL POSITIONS requested by user");
    account_->refresh();
    for (auto& pos : account_->summary().positions) {
        if (pos.quantity <= 0.0 || pos.symbol.empty()) continue;
        try {
            orders_->sell_market(pos.symbol, pos.quantity);
            LOG_INFO("Force-closed " + pos.symbol + " qty=" + std::to_string(pos.quantity));
        } catch (const std::exception& e) {
            LOG_ERROR("Force-close failed for " + pos.symbol + ": " + e.what());
        }
    }
}

void AgentCore::loop() {
    while (state_ != AgentState::STOPPED) {
        if (state_ == AgentState::PAUSED || state_ == AgentState::HALTED) {
            std::this_thread::sleep_for(std::chrono::seconds(5));
            continue;
        }

        if (state_ == AgentState::RUNNING) {
            try {
                tick();
            } catch (const std::exception& e) {
                LOG_ERROR("Tick error: " + std::string(e.what()));
            }
        }

        for (int i = 0; i < cfg_.poll_interval_secs && state_ != AgentState::STOPPED; ++i)
            std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void AgentCore::tick() {
    // 1. Try token refresh if needed
    handle_token_refresh();

    // 2. Refresh account data
    account_->refresh();

    // Check daily loss limit
    if (risk_->daily_limit_breached()) {
        LOG_WARN("Daily loss limit breached! Halting trading for today.");
        state_ = AgentState::HALTED;
        return;
    }

    // 3. Refresh market data
    market_->refresh_quotes(cfg_.watchlist);
    for (const auto& sym : cfg_.watchlist)
        market_->fetch_history(sym, "5minute", "day");

    // 4. Manage existing positions (stop-loss / take-profit)
    engine_->manage_positions();

    // 5. Run strategy cycle
    engine_->run_cycle(cfg_.watchlist);

    // 6. Refresh open orders
    orders_->refresh_open_orders();
}

void AgentCore::handle_token_refresh() {
    if (refresh_token_.empty()) return;
    try {
        auto result = api_->refresh_token(refresh_token_, client_id_);
        if (!result.access_token.empty()) {
            api_->set_token(result.access_token);
            refresh_token_ = result.refresh_token;
            LOG_DEBUG("Token refreshed");
        }
    } catch (const std::exception& e) {
        LOG_WARN("Token refresh failed (will re-auth next tick): " + std::string(e.what()));
    }
}
