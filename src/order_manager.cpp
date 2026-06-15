#include "order_manager.h"
#include "logger.h"
#include <atomic>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <chrono>
#include <ctime>

OrderManager::OrderManager(std::shared_ptr<RobinhoodAPI> api,
                             std::shared_ptr<Account>      account,
                             bool                          paper_trading)
    : api_(std::move(api)), account_(std::move(account)), paper_trading_(paper_trading) {}

std::string OrderManager::next_paper_id() {
    static std::atomic<int> counter{1};
    return "PAPER-" + std::to_string(counter.fetch_add(1));
}

OrderStatus OrderManager::parse_status(const std::string& s) {
    if (s == "filled")            return OrderStatus::FILLED;
    if (s == "partially_filled")  return OrderStatus::PARTIALLY_FILLED;
    if (s == "cancelled")         return OrderStatus::CANCELLED;
    if (s == "failed" || s == "rejected") return OrderStatus::FAILED;
    if (s == "pending" || s == "confirmed" || s == "queued") return OrderStatus::PENDING;
    return OrderStatus::UNKNOWN;
}

std::string OrderManager::place(const std::string& symbol, OrderSide side,
                                 OrderType type, double qty, double price) {
    if (paper_trading_) {
        Order o;
        o.id       = next_paper_id();
        o.symbol   = symbol;
        o.side     = side;
        o.type     = type;
        o.quantity = qty;
        o.price    = price;
        o.paper    = true;
        o.status   = OrderStatus::FILLED;
        o.filled_qty = qty;
        // Use last known quote price for market orders
        o.avg_fill_price = (price > 0.0) ? price : 0.0;

        auto now = std::chrono::system_clock::now();
        auto t   = std::chrono::system_clock::to_time_t(now);
        std::ostringstream ss;
        ss << std::put_time(std::gmtime(&t), "%Y-%m-%dT%H:%M:%SZ");
        o.created_at = ss.str();

        open_orders_[o.id] = o;
        history_.push_back(o);

        LOG_INFO("[PAPER] " + std::string(side == OrderSide::BUY ? "BUY" : "SELL")
                 + " " + std::to_string(qty) + " " + symbol
                 + " id=" + o.id);
        return o.id;
    }

    // Live order
    auto instr_j = api_->get_instrument_by_symbol(symbol);
    if (!instr_j.contains("results") || instr_j["results"].empty())
        throw std::runtime_error("Instrument not found for symbol: " + symbol);

    std::string instr_url = instr_j["results"][0].value("url", "");
    std::string side_str  = (side == OrderSide::BUY) ? "buy" : "sell";
    std::string type_str  = (type == OrderType::MARKET) ? "market" : "limit";

    auto resp_j = api_->place_order(account_->account_url(), instr_url,
                                    symbol, side_str, type_str, qty, price);

    Order o;
    o.id             = resp_j.value("id", "");
    o.symbol         = symbol;
    o.side           = side;
    o.type           = type;
    o.quantity       = qty;
    o.price          = price;
    o.paper          = false;
    o.status         = parse_status(resp_j.value("state", ""));
    o.created_at     = resp_j.value("created_at", "");

    open_orders_[o.id] = o;
    history_.push_back(o);

    LOG_INFO("[LIVE] " + side_str + " " + type_str + " " + std::to_string(qty)
             + " " + symbol + " id=" + o.id);
    return o.id;
}

std::string OrderManager::buy_market(const std::string& symbol, double qty) {
    return place(symbol, OrderSide::BUY, OrderType::MARKET, qty, 0.0);
}

std::string OrderManager::buy_limit(const std::string& symbol, double qty, double price) {
    return place(symbol, OrderSide::BUY, OrderType::LIMIT, qty, price);
}

std::string OrderManager::sell_market(const std::string& symbol, double qty) {
    return place(symbol, OrderSide::SELL, OrderType::MARKET, qty, 0.0);
}

std::string OrderManager::sell_limit(const std::string& symbol, double qty, double price) {
    return place(symbol, OrderSide::SELL, OrderType::LIMIT, qty, price);
}

bool OrderManager::cancel(const std::string& order_id) {
    if (paper_trading_) {
        auto it = open_orders_.find(order_id);
        if (it != open_orders_.end()) {
            it->second.status = OrderStatus::CANCELLED;
            open_orders_.erase(it);
            return true;
        }
        return false;
    }

    try {
        api_->cancel_order(order_id);
        auto it = open_orders_.find(order_id);
        if (it != open_orders_.end()) {
            it->second.status = OrderStatus::CANCELLED;
            open_orders_.erase(it);
        }
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("cancel order " + order_id + " failed: " + e.what());
        return false;
    }
}

void OrderManager::refresh_open_orders() {
    if (paper_trading_) return;

    try {
        auto j = api_->get_orders();
        if (!j.contains("results")) return;

        for (auto& o_j : j["results"]) {
            std::string id     = o_j.value("id", "");
            std::string state  = o_j.value("state", "");
            OrderStatus status = parse_status(state);

            auto it = open_orders_.find(id);
            if (it != open_orders_.end()) {
                it->second.status     = status;
                it->second.filled_qty = std::stod(o_j.value("cumulative_quantity", "0"));
                if (!o_j.value("average_price", "").empty() && o_j["average_price"] != nullptr)
                    it->second.avg_fill_price = std::stod(o_j["average_price"].get<std::string>());

                if (status == OrderStatus::FILLED ||
                    status == OrderStatus::CANCELLED ||
                    status == OrderStatus::FAILED) {
                    open_orders_.erase(it);
                }
            }
        }
    } catch (const std::exception& e) {
        LOG_WARN("refresh_open_orders failed: " + std::string(e.what()));
    }
}

Order OrderManager::get_order(const std::string& order_id) const {
    auto it = open_orders_.find(order_id);
    if (it != open_orders_.end()) return it->second;
    for (auto& h : history_)
        if (h.id == order_id) return h;
    return {};
}

std::vector<Order> OrderManager::open_orders() const {
    std::vector<Order> result;
    for (auto& [id, o] : open_orders_) result.push_back(o);
    return result;
}
