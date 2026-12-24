#include "interpreter/value.h"
#include <sstream>

std::string valueToString(const Value& v) {
    if (std::holds_alternative<int64_t>(v)) {
        return std::to_string(std::get<int64_t>(v));
    }
    if (std::holds_alternative<double>(v)) {
        std::ostringstream oss;
        oss << std::get<double>(v);
        return oss.str();
    }
    if (std::holds_alternative<bool>(v)) {
        return std::get<bool>(v) ? "true" : "false";
    }
    if (std::holds_alternative<std::string>(v)) {
        return std::get<std::string>(v);
    }
    return "<void>";
}
