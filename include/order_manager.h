#pragma once
#include <string>
#include <vector>
#include <map>
#include <memory>
#include "robinhood_api.h"
#include "account.h"

enum class OrderSide { BUY, SELL };
enum class OrderType { MARKET, LIMIT };
enum class OrderStatus { PENDING, FILLED, PARTIALLY_FILLED, CANCELLED, FAILED, UNKNOWN };

struct Order {
    std::string  id;
    std::string  symbol;
    OrderSide    side   = OrderSide::BUY;
    OrderType    type   = OrderType::MARKET;
    OrderStatus  status = OrderStatus::PENDING;
    double       quantity     = 0.0;
    double       filled_qty   = 0.0;
    double       price        = 0.0;
    double       avg_fill_price = 0.0;
    std::string  created_at;
    bool         paper        = false;  // paper trade flag
};

class OrderManager {
public:
    OrderManager(std::shared_ptr<RobinhoodAPI> api,
                 std::shared_ptr<Account>      account,
                 bool                          paper_trading);

    // Returns order id (or simulated id for paper trades)
    std::string buy_market(const std::string& symbol, double quantity);
    std::string buy_limit(const std::string& symbol, double quantity, double price);
    std::string sell_market(const std::string& symbol, double quantity);
    std::string sell_limit(const std::string& symbol, double quantity, double price);
    bool        cancel(const std::string& order_id);

    void        refresh_open_orders();
    Order       get_order(const std::string& order_id) const;
    std::vector<Order> open_orders() const;
    std::vector<Order> order_history() const { return history_; }

    bool is_paper() const { return paper_trading_; }

private:
    std::shared_ptr<RobinhoodAPI> api_;
    std::shared_ptr<Account>      account_;
    bool paper_trading_;

    std::map<std::string, Order> open_orders_;
    std::vector<Order>           history_;

    std::string place(const std::string& symbol, OrderSide side,
                      OrderType type, double qty, double price);
    static OrderStatus parse_status(const std::string& s);
    static std::string next_paper_id();
};
