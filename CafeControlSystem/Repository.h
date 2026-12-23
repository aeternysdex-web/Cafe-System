#pragma once
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <ostream>
#include <string>
#include <vector>
#include "Exceptions.h"

template <typename T>
class Repository {
public:
    void add(const T& item) { items_.push_back(item); }

    void removeAt(std::size_t index) {
        if (index >= items_.size())
            throw IndexError("Элемент с номером " + std::to_string(index) + " не существует");
        items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(index));
    }

    T& at(std::size_t index) {
        if (index >= items_.size())
            throw IndexError("Элемент с номером " + std::to_string(index) + " не существует");
        return items_[index];
    }
    const T& at(std::size_t index) const {
        if (index >= items_.size())
            throw IndexError("Элемент с номером " + std::to_string(index) + " не существует");
        return items_[index];
    }

    template <typename Pred>
    T* findIf(Pred pred) {
        auto found = std::find_if(items_.begin(), items_.end(), pred);
        return found == items_.end() ? nullptr : &*found;
    }
    template <typename Pred>
    const T* findIf(Pred pred) const {
        auto found = std::find_if(items_.begin(), items_.end(), pred);
        return found == items_.end() ? nullptr : &*found;
    }

    template <typename Pred>
    int indexIf(Pred pred) const {
        auto found = std::find_if(items_.begin(), items_.end(), pred);
        if (found == items_.end()) return -1;
        return static_cast<int>(found - items_.begin());
    }

    template <typename ToText>
    void print(std::ostream& out, ToText toText) const {
        for (std::size_t i = 0; i < items_.size(); ++i)
            out << (i + 1) << ". " << toText(items_[i]) << "\n";
    }

    void clear() { items_.clear(); }
    bool empty() const { return items_.empty(); }
    std::size_t size() const { return items_.size(); }

    std::vector<T>& all() { return items_; }
    const std::vector<T>& all() const { return items_; }

private:
    std::vector<T> items_;
};

template <typename Container, typename Value, typename Pred>
double sumBy(const Container& items, Value value, Pred pred) {
    double sum = 0;
    for (const auto& item : items)
        if (pred(item)) sum += value(item);
    return sum;
}

template <typename Container, typename Value>
double sumBy(const Container& items, Value value) {
    double sum = 0;
    for (const auto& item : items) sum += value(item);
    return sum;
}

template <typename Container, typename Pred>
int countIf(const Container& items, Pred pred) {
    int count = 0;
    for (const auto& item : items)
        if (pred(item)) ++count;
    return count;
}

template <typename Container, typename Pred>
std::vector<typename Container::value_type> findAllIf(const Container& items, Pred pred) {
    std::vector<typename Container::value_type> result;
    std::copy_if(items.begin(), items.end(), std::back_inserter(result), pred);
    return result;
}