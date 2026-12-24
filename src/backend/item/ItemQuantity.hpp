#pragma once

#include <string>

namespace warlock {

// Id de item e quantidade (kits, receitas, desmonte). Em arquivo próprio para as classes usarem sem Item.hpp.
struct ItemQuantity {
    std::string id;
    int qtd = 1;
};

} // namespace warlock
