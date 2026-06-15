#include "agent_core.h"
#include "monitor.h"
#include "config.h"
#include "logger.h"
#include <iostream>
#include <csignal>
#include <memory>
#include <atomic>
#include <thread>

static std::atomic<bool> g_shutdown{false};
static std::shared_ptr<AgentCore> g_agent;

static void signal_handler(int sig) {
    std::cout << "\n[Signal " << sig << "] Shutting down...\n";
    g_shutdown = true;
    if (g_agent) g_agent->stop();
}

static void print_banner() {
    std::cout << R"(
 ____       _     _       _                     _
|  _ \ ___ | |__ (_)_ __ | |__   ___   ___   __| |
| |_) / _ \| '_ \| | '_ \| '_ \ / _ \ / _ \ / _` |
|  _ < (_) | |_) | | | | | | | | (_) | (_) | (_| |
|_| \_\___/|_.__/|_|_| |_|_| |_|\___/ \___/ \__,_|

         Agentic Trading Agent  —  C++ Edition
)" << "\n";
}

int main(int argc, char* argv[]) {
    std::signal(SIGINT,  signal_handler);
    std::signal(SIGTERM, signal_handler);

    std::string config_path = "config/agent_config.json";
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "--config" || arg == "-c") && i + 1 < argc)
            config_path = argv[++i];
        else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: " << argv[0] << " [--config path]\n";
            return 0;
        }
    }

    print_banner();

    // Load config
    AgentConfig cfg;
    try {
        cfg = Config::load(config_path);
        std::cout << "Loaded config from: " << config_path << "\n";
    } catch (const std::exception& e) {
        std::cerr << "Config error: " << e.what() << "\n";
        std::cerr << "Create a config file based on config/agent_config.json.example\n";
        return 1;
    }

    // Init logger
    Logger::instance().init(cfg.log_file,
                             cfg.paper_trading ? LogLevel::DEBUG : LogLevel::INFO);

    LOG_INFO("=== Robinhood Agent starting ===");
    LOG_INFO("Mode: " + std::string(cfg.paper_trading ? "PAPER TRADING" : "LIVE TRADING"));
    LOG_INFO("Strategy: " + cfg.strategy.name);
    LOG_INFO("Watchlist: " + std::to_string(cfg.watchlist.size()) + " symbols");
    LOG_INFO("Poll interval: " + std::to_string(cfg.poll_interval_secs) + "s");

    if (cfg.watchlist.empty()) {
        std::cerr << "No symbols in watchlist. Add them to config.\n";
        return 1;
    }

    // Safety confirmation for live trading
    if (!cfg.paper_trading) {
        std::cout << "\n*** WARNING: LIVE TRADING MODE ***\n"
                  << "Real money will be used. Type 'CONFIRM' to proceed: ";
        std::string confirm;
        std::getline(std::cin, confirm);
        if (confirm != "CONFIRM") {
            std::cout << "Aborted.\n";
            return 0;
        }
    }

    // Build and start agent
    g_agent = std::make_shared<AgentCore>(cfg);

    if (!g_agent->authenticate()) {
        std::cerr << "Authentication failed. Check credentials.\n";
        return 1;
    }

    if (!cfg.auto_start) {
        std::cout << "\nAgent ready. Press Enter to start trading loop, or Ctrl+C to quit.\n";
        std::cin.ignore();
    }

    // Start agent loop in background thread
    std::thread agent_thread([&]() {
        g_agent->start();
        // Wait for stop signal
        while (g_agent->state() != AgentState::STOPPED && !g_shutdown) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        g_agent->stop();
    });

    // Run monitor (blocking) in main thread
    auto monitor = std::make_shared<Monitor>(g_agent);
    monitor->run();

    // Cleanup
    g_shutdown = true;
    g_agent->stop();
    if (agent_thread.joinable()) agent_thread.join();

    LOG_INFO("=== Robinhood Agent exited cleanly ===");
    std::cout << "Goodbye.\n";
    return 0;
}
