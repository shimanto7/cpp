#pragma once
#include "config.h"
#include "account.h"
#include "market_data.h"
#include "order_manager.h"
#include "risk_manager.h"
#include "decision_engine.h"
#include "robinhood_api.h"
#include "http_client.h"
#include <memory>
#include <atomic>
#include <thread>
#include <mutex>

enum class AgentState {
    STOPPED,
    AUTHENTICATING,
    RUNNING,
    PAUSED,
    HALTED   // daily loss limit hit
};

class AgentCore {
public:
    explicit AgentCore(const AgentConfig& cfg);

    bool        authenticate();          // returns false if auth fails
    void        start();                 // begin autonomous loop
    void        pause();                 // pause without stopping
    void        resume();
    void        stop();
    void        force_close_all();       // emergency: close all positions

    AgentState  state() const { return state_.load(); }
    std::string state_str() const;

    // Accessors for monitor
    std::shared_ptr<Account>        account()   const { return account_; }
    std::shared_ptr<MarketData>     market()    const { return market_; }
    std::shared_ptr<OrderManager>   orders()    const { return orders_; }
    std::shared_ptr<DecisionEngine> engine()    const { return engine_; }
    const AgentConfig&              config()    const { return cfg_; }

private:
    AgentConfig cfg_;
    std::string refresh_token_;
    std::string client_id_;

    std::shared_ptr<HttpClient>     http_;
    std::shared_ptr<RobinhoodAPI>   api_;
    std::shared_ptr<Account>        account_;
    std::shared_ptr<MarketData>     market_;
    std::shared_ptr<OrderManager>   orders_;
    std::shared_ptr<RiskManager>    risk_;
    std::shared_ptr<DecisionEngine> engine_;

    std::atomic<AgentState>         state_{AgentState::STOPPED};
    std::thread                     loop_thread_;
    std::mutex                      run_mutex_;

    void loop();
    void tick();
    void handle_token_refresh();
};
