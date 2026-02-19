#pragma once

#include "types.h"
#include <vector>

class Classifier {
public:
    // Classify sensitive data in result set
    std::vector<Classification> classify(const ResultSet& result);
    
private:
    bool isEmailColumn(const std::string& columnName);
    bool isPhoneColumn(const std::string& columnName);
};
