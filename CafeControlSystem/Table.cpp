#include "Table.h"
#include "Exceptions.h"
#include "Utils.h"

Table::Table(const std::string& name)
    : name_(trim(name)), status_(TableStatus::Free), orderNumber_(0) {
    checkText(name, "Название стола");
}

std::string Table::statusText() const {
    switch (status_) {
    case TableStatus::Free: return "свободен";
    case TableStatus::Unpaid: return "не оплачен";
    default: return "занят";
    }
}

void Table::rename(const std::string& name) {
    checkText(name, "Название стола");
    name_ = trim(name);
}

void Table::take(int orderNumber, bool paid) {
    if (status_ != TableStatus::Free) {
        throw RuleViolationError("Стол «" + name_ + "» не свободен (" + statusText() + ")");
    }
    status_ = paid ? TableStatus::Occupied : TableStatus::Unpaid;
    orderNumber_ = orderNumber;
}

void Table::pay() {
    if (status_ != TableStatus::Unpaid) {
        throw RuleViolationError("За столом «" + name_ + "» нет неоплаченного счёта");
    }
    status_ = TableStatus::Occupied;
}

void Table::release() {
    if (status_ == TableStatus::Free) {
        throw RuleViolationError("Стол «" + name_ + "» уже свободен");
    }
    if (status_ == TableStatus::Unpaid) {
        throw RuleViolationError("Сначала оплатите счёт стола «" + name_ + "»");
    }
    status_ = TableStatus::Free;
    orderNumber_ = 0;
}