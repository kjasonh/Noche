#include "interpreter/environment.h"

Environment::Environment(Environment* enclosing) : enclosing_(enclosing) {}

void Environment::define(const std::string& name, Value value) {
    values_[name] = std::move(value);
}

bool Environment::assign(const std::string& name, const Value& value) {
    auto it = values_.find(name);
    if (it != values_.end()) {
        it->second = value;
        return true;
    }
    if (enclosing_ != nullptr) {
        return enclosing_->assign(name, value);
    }
    return false;
}

std::optional<Value> Environment::get(const std::string& name) const {
    auto it = values_.find(name);
    if (it != values_.end()) {
        return it->second;
    }
    if (enclosing_ != nullptr) {
        return enclosing_->get(name);
    }
    return std::nullopt;
}
