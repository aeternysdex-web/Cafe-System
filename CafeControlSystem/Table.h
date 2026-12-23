#pragma once
#include <string>

enum class TableStatus 
{
    Free,      
    Unpaid,    
    Occupied   
};

class Table {
public:
    explicit Table(const std::string& name);

    const std::string& name() const { return name_; }
    TableStatus status() const { return status_; }
    int orderNumber() const { return orderNumber_; } 
    bool isFree() const { return status_ == TableStatus::Free; }
    std::string statusText() const;

    void rename(const std::string& name);

    void take(int orderNumber, bool paid); 
    void pay();                            
    void release();          
    void restore(TableStatus status, int orderNumber);
    friend bool operator==(const Table& a, const Table& b) { return a.name_ == b.name_; }

private:
    std::string name_;
    TableStatus status_;
    int orderNumber_;
};