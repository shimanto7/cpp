#include "monitor.h"
#include "logger.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <chrono>
#include <thread>
#include <ctime>

Monitor::Monitor(std::shared_ptr<AgentCore> agent) : agent_(std::move(agent)) {}

void Monitor::clear_screen() {
    std::cout << "\033[2J\033[H" << std::flush;
}

void Monitor::move_cursor(int row, int col) {
    std::cout << "\033[" << row << ";" << col << "H";
}

std::string Monitor::color(const std::string& text, int ansi_code) {
    return "\033[" + std::to_string(ansi_code) + "m" + text + "\033[0m";
}

void Monitor::print_header() {
    auto now = std::chrono::system_clock::now();
    auto t   = std::chrono::system_clock::to_time_t(now);
    std::ostringstream ts;
    ts << std::put_time(std::localtime(&t), "%Y-%m-%d %H:%M:%S");

    std::string mode = agent_->config().paper_trading
                     ? color("[PAPER TRADING]", 33)   // yellow
                     : color("[LIVE TRADING]",  31);   // red

    std::cout << color("========== Robinhood Agentic Account ===========", 36) << "\n"
              << " State: " << color(agent_->state_str(), 32)
              << "  " << mode
              << "  " << ts.str() << "\n"
              << color("=================================================", 36) << "\n";
}

void Monitor::print_account() {
    if (!agent_->account()) return;
    auto summary = agent_->account()->summary();

    double pnl_pct = agent_->account()->day_pnl_pct();
    std::string pnl_color = (pnl_pct >= 0) ? color("+", 32) : color("", 31);

    std::cout << "\n" << color("--- Account ---", 36) << "\n"
              << std::fixed << std::setprecision(2)
              << "  Equity:       $" << summary.equity << "\n"
              << "  Cash:         $" << summary.cash   << "\n"
              << "  Buying Power: $" << summary.buying_power << "\n"
              << "  Day P&L:      " << (pnl_pct >= 0 ? "+" : "") << pnl_pct << "%\n";
}

void Monitor::print_positions() {
    if (!agent_->account()) return;
    auto positions = agent_->account()->summary().positions;

    std::cout << "\n" << color("--- Positions ---", 36) << "\n";
    if (positions.empty()) {
        std::cout << "  (no open positions)\n";
        return;
    }

    std::cout << std::left
              << "  " << std::setw(8) << "Symbol"
              << std::setw(10) << "Qty"
              << std::setw(12) << "Avg Cost"
              << std::setw(12) << "Price"
              << std::setw(12) << "P&L"
              << "P&L %\n"
              << "  " << std::string(62, '-') << "\n";

    for (auto& pos : positions) {
        if (pos.quantity <= 0.0) continue;
        Quote q;
        if (agent_->market()) q = agent_->market()->get_quote(pos.symbol);
        pos.current_price = q.last_price;

        double pnl     = pos.unrealized_pnl();
        double pnl_pct = pos.unrealized_pnl_pct();
        int    col     = (pnl >= 0) ? 32 : 31;

        std::ostringstream row;
        row << std::fixed << std::setprecision(2)
            << "  " << std::setw(8) << pos.symbol
            << std::setw(10) << pos.quantity
            << "$" << std::setw(11) << pos.average_buy_price
            << "$" << std::setw(11) << pos.current_price
            << "$" << std::setw(11) << pnl
            << (pnl_pct >= 0 ? "+" : "") << pnl_pct << "%";
        std::cout << color(row.str(), col) << "\n";
    }
}

void Monitor::print_orders() {
    if (!agent_->orders()) return;
    auto orders = agent_->orders()->open_orders();

    std::cout << "\n" << color("--- Open Orders ---", 36) << "\n";
    if (orders.empty()) {
        std::cout << "  (no open orders)\n";
        return;
    }

    for (auto& o : orders) {
        std::cout << "  " << o.id << "  "
                  << (o.side == OrderSide::BUY ? color("BUY", 32) : color("SELL", 31))
                  << " " << o.quantity << " " << o.symbol
                  << (o.paper ? " [paper]" : "") << "\n";
    }
}

void Monitor::print_decisions() {
    if (!agent_->engine()) return;
    auto decisions = agent_->engine()->recent_decisions();

    std::cout << "\n" << color("--- Recent Decisions ---", 36) << "\n";
    if (decisions.empty()) {
        std::cout << "  (none yet)\n";
        return;
    }

    for (auto& d : decisions) {
        std::string action;
        int col = 37;
        if (d.action == Signal::BUY)  { action = "BUY";  col = 32; }
        if (d.action == Signal::SELL) { action = "SELL"; col = 31; }
        if (d.action == Signal::HOLD) { action = "HOLD"; col = 37; }

        std::cout << "  " << color(action, col) << " " << d.symbol
                  << " qty=" << std::fixed << std::setprecision(4) << d.quantity
                  << " | " << d.reason
                  << (d.executed ? " [EXECUTED]" : " [SKIPPED]") << "\n";
    }
}

void Monitor::print_commands() {
    std::cout << "\n" << color("--- Commands ---", 36) << "\n"
              << "  p=pause  r=resume  c=close-all  s=status  q=quit\n";
}

void Monitor::render() {
    clear_screen();
    print_header();
    print_account();
    print_positions();
    print_orders();
    print_decisions();
    print_commands();
    std::cout << "\n> " << std::flush;
}

bool Monitor::handle_command(char c) {
    switch (c) {
        case 'p': case 'P':
            agent_->pause();
            LOG_INFO("Monitor: pause command");
            break;
        case 'r': case 'R':
            agent_->resume();
            LOG_INFO("Monitor: resume command");
            break;
        case 'c': case 'C':
            std::cout << "\nAre you sure? Force-close ALL positions? (y/N): ";
            char confirm;
            std::cin >> confirm;
            if (confirm == 'y' || confirm == 'Y') {
                agent_->force_close_all();
            }
            break;
        case 's': case 'S':
            render();
            break;
        case 'q': case 'Q':
            std::cout << "\nStopping agent...\n";
            agent_->stop();
            return false;
        default:
            break;
    }
    return true;
}

void Monitor::run() {
    // Set terminal to raw input (no echo, char-by-char)
    // For simplicity, use line-buffered mode
    std::cout << "Monitor started. Commands: p=pause r=resume c=close-all s=status q=quit\n";
    std::cout << "Refreshing every 5 seconds. Press a key + Enter.\n\n";

    while (agent_->state() != AgentState::STOPPED) {
        render();
        // Poll for input with timeout
        std::this_thread::sleep_for(std::chrono::seconds(5));
    }
}
