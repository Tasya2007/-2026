#include "model/discount.hpp"

namespace post::model {

core::Money PercentDiscount::apply(core::Money fee) const {
    return fee - fee.percent(percent_);
}

std::string PercentDiscount::name() const {
    return "скидка " + std::to_string(percent_) + " %";
}

core::Money VolumeDiscount::apply(core::Money fee) const {
    int percent = fee >= core::Money(1000) ? 10 : 5;  // от 10 р. – 10 %
    return fee - fee.percent(percent);
}

std::unique_ptr<IDiscountPolicy> makeDiscount(Category category) {
    switch (category) {
        case Category::Preferential:
            return std::make_unique<PercentDiscount>(20);
        case Category::Corporate:
            return std::make_unique<VolumeDiscount>();
        case Category::Regular:
        default:
            return std::make_unique<NoDiscount>();
    }
}

}  // namespace post::model
