#include "Table.h"
#include "Utils.h"
#include <stdexcept>

Table::Table(const std::string& name)
    : name_(trim(name)), status_(TableStatus::Free), orderNumber_(0) {
    if (name_.empty()) throw std::invalid_argument("Название стола не может быть пустым");
}

std::string Table::statusText() const {
    switch (status_) {
    case TableStatus::Free: return "свободен";
    case TableStatus::Unpaid: return "не оплачен";
    default: return "занят";
    }
}

void Table::rename(const std::string& name) {
    std::string clean = trim(name);
    if (clean.empty()) throw std::invalid_argument("Название стола не может быть пустым");
    name_ = clean;
}

void Table::take(int orderNumber, bool paid) {
    if (status_ != TableStatus::Free) {
        throw std::runtime_error("Стол «" + name_ + "» не свободен (" + statusText() + ")");
    }
    status_ = paid ? TableStatus::Occupied : TableStatus::Unpaid;
    orderNumber_ = orderNumber;
}

void Table::pay() {
    if (status_ != TableStatus::Unpaid) {
        throw std::runtime_error("За столом «" + name_ + "» нет неоплаченного счёта");
    }
    status_ = TableStatus::Occupied;
}

void Table::release() {
    if (status_ == TableStatus::Free) {
        throw std::runtime_error("Стол «" + name_ + "» уже свободен");
    }
    //нельзя освободить стол, пока по нему не оплачен счёт
    if (status_ == TableStatus::Unpaid) {
        throw std::runtime_error("Сначала оплатите счёт стола «" + name_ + "»");
    }
    status_ = TableStatus::Free;
    orderNumber_ = 0;
}