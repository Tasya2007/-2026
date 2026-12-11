// Паттерн «Стратегия»: способ расчёта скидки по категории клиента.
#pragma once

#include <memory>
#include <string>

#include "core/money.hpp"
#include "model/enums.hpp"

namespace post::model {

class IDiscountPolicy {
public:
    virtual ~IDiscountPolicy() = default;
    virtual core::Money apply(core::Money fee) const = 0;
    virtual std::string name() const = 0;
};

class NoDiscount : public IDiscountPolicy {
public:
    core::Money apply(core::Money fee) const override { return fee; }
    std::string name() const override { return "без скидки"; }
};

class PercentDiscount : public IDiscountPolicy {
public:
    explicit PercentDiscount(int percent) : percent_(percent) {}
    core::Money apply(core::Money fee) const override;
    std::string name() const override;

private:
    int percent_;
};

// Корпоративная скидка зависит от суммы сбора.
class VolumeDiscount : public IDiscountPolicy {
public:
    core::Money apply(core::Money fee) const override;
    std::string name() const override { return "корпоративная скидка"; }
};

std::unique_ptr<IDiscountPolicy> makeDiscount(Category category);

}  // namespace post::model
