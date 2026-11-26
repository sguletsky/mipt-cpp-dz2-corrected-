#include <cctype>
#include <charconv>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct FleetError : std::runtime_error { using std::runtime_error::runtime_error; };
struct InputError : FleetError { using FleetError::FleetError; };
struct InspectionError : FleetError { using FleetError::FleetError; };

class InventoryItem {
public:
    const std::string id, name;
    InventoryItem(std::string id, std::string name)
        : id(std::move(id)), name(std::move(name)) {}
    virtual ~InventoryItem() = default;
    virtual bool forNovice() const = 0;
    virtual void inspect() const {}
};

std::ostream& operator<<(std::ostream& out, const InventoryItem& item) {
    return out << item.id << ' ' << item.name;
}
bool operator<(const InventoryItem& a, const InventoryItem& b) { return a.id < b.id; }

class Transport : public InventoryItem {
    int score_;
public:
    Transport(std::string id, std::string name, int score)
        : InventoryItem(std::move(id), std::move(name)), score_(score) {
        if (score < 1 || score > 10) throw InputError("score must be 1..10");
    }
    bool forNovice() const override { return score_ >= 6; }
    void inspect() const override {
        auto label = name;
        for (char& c : label) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (label.find("broken") != std::string::npos) throw InspectionError("inspection failed");
    }
};
struct Bike : Transport { using Transport::Transport; };
struct Equipment : InventoryItem {
    using InventoryItem::InventoryItem;
    bool forNovice() const override { return false; }
};
struct Helmet : Equipment { using Equipment::Equipment; };

struct EnergyConsumer {
    virtual ~EnergyConsumer() = default;
    virtual double dailyEnergy() const = 0;
};

template<class Base>
class Powered : public Base, public EnergyConsumer {
    double consumption_;
public:
    template<class... Args>
    Powered(double consumption, Args&&... args)
        : Base(std::forward<Args>(args)...), consumption_(consumption) {
        if (!std::isfinite(consumption) || consumption < 0) throw InputError("invalid energy");
    }
    double dailyEnergy() const override { return consumption_; }
};
struct Scooter : Powered<Transport> { using Powered::Powered; };
struct ElectricBike : Powered<Bike> { using Powered::Powered; };
struct Dock : Powered<Equipment> { using Powered::Powered; };

template<class T>
T read(std::istream& in) {
    T value{};
    if (!(in >> value)) throw InputError("missing or invalid argument");
    if (!in.eof() && !std::isspace(in.peek())) throw InputError("invalid argument");
    return value;
}
void requireEnd(std::istream& in) {
    std::string extra;
    if (in >> extra) throw InputError("unexpected arguments");
}

std::unique_ptr<InventoryItem> parseItem(std::istream& in) {
    auto type = read<std::string>(in);
    int number{};
    auto parsed = std::from_chars(type.data(), type.data() + type.size(), number);
    if (parsed.ec == std::errc{} && parsed.ptr == type.data() + type.size() && number > 0) {
        auto condition = read<std::string>(in);
        std::string name;
        if (!std::getline(in >> std::ws, name) || name.empty()) throw InputError("missing name");
        if (condition == "fail") throw InspectionError("inspection failed");
        if (condition != "ok") throw InputError("expected ok or fail");
        return std::make_unique<Equipment>(std::to_string(number), name);
    }
    auto id = read<std::string>(in);
    auto name = read<std::string>(in);
    if (type == "helmet") return std::make_unique<Helmet>(id, name);
    if (type == "bike") return std::make_unique<Bike>(id, name, read<int>(in));
    auto energy = read<double>(in);
    if (type == "dock") return std::make_unique<Dock>(energy, id, name);
    auto score = read<int>(in);
    if (type == "scooter") return std::make_unique<Scooter>(energy, id, name, score);
    if (type == "ebike") return std::make_unique<ElectricBike>(energy, id, name, score);
    throw InputError("unknown item type");
}

class Fleet {
    std::map<std::string, std::shared_ptr<InventoryItem>> items_;
    std::weak_ptr<InventoryItem> focus_;
public:
    void add(std::unique_ptr<InventoryItem> item) {
        item->inspect();
        const auto id = item->id;
        if (!items_.try_emplace(id, std::move(item)).second) throw InputError("duplicate id");
    }
    void remove(const std::string& id) {
        if (!items_.erase(id)) throw InputError("id not found");
    }
    void focus(const std::string& id) {
        auto pos = items_.find(id);
        if (pos == items_.end()) throw InputError("id not found");
        focus_ = pos->second;
    }
    void showFocus() const {
        if (auto item = focus_.lock()) std::cout << *item << '\n';
        else std::cout << "expired\n";
    }
    void list(bool novicesOnly) const {
        bool printed = false;
        for (const auto& entry : items_) {
            if (novicesOnly && !entry.second->forNovice()) continue;
            std::cout << *entry.second << '\n';
            printed = true;
        }
        if (!printed) std::cout << "empty\n";
    }
    void energyReport(bool peakOnly) const {
        double total = 0, peak = -1;
        const InventoryItem* leader = nullptr;
        for (const auto& entry : items_) {
            auto consumer = dynamic_cast<const EnergyConsumer*>(entry.second.get());
            if (!consumer) continue;
            double energy = consumer->dailyEnergy();
            total += energy;
            if (energy > peak || (energy == peak && *entry.second < *leader)) {
                leader = entry.second.get();
                peak = energy;
            }
        }
        if (!peakOnly) std::cout << std::fixed << std::setprecision(1) << total << '\n';
        else if (leader) std::cout << *leader << '\n';
        else std::cout << "empty\n";
    }
};

int main() {
    Fleet fleet;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream input(line);
        std::string command;
        if (!(input >> command)) continue;
        try {
            if (command == "add") {
                auto item = parseItem(input);
                requireEnd(input);
                fleet.add(std::move(item));
                std::cout << "added\n";
            } else if (command == "focus" || command == "remove") {
                auto id = read<std::string>(input);
                requireEnd(input);
                if (command == "focus") {
                    fleet.focus(id);
                    std::cout << "focused\n";
                } else {
                    fleet.remove(id);
                    std::cout << "removed\n";
                }
            } else {
                requireEnd(input);
                if (command == "quit") break;
                if (command == "show_focus") fleet.showFocus();
                else if (command == "list" || command == "novice") fleet.list(command == "novice");
                else if (command == "energy" || command == "peak") fleet.energyReport(command == "peak");
                else throw InputError("unknown command");
            }
        } catch (const FleetError& e) {
            std::cout << "error: " << e.what() << '\n';
        }
    }
}
