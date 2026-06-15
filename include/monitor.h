#pragma once
#include "agent_core.h"
#include <memory>
#include <atomic>
#include <thread>

// Terminal-based interactive monitor.
// Renders account summary, positions, recent decisions and pending orders.
// Accepts keyboard commands for human override.
class Monitor {
public:
    explicit Monitor(std::shared_ptr<AgentCore> agent);

    void run();   // blocking: shows UI and handles commands until quit

private:
    std::shared_ptr<AgentCore> agent_;

    void render();
    void print_header();
    void print_account();
    void print_positions();
    void print_orders();
    void print_decisions();
    void print_commands();

    bool handle_command(char c);

    static void clear_screen();
    static void move_cursor(int row, int col);
    static std::string color(const std::string& text, int ansi_code);
};
