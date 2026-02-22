/*
 * Classifier Implementation
 * Detects PII by column name pattern matching
 */
#include "Classifier.h"
#include <algorithm>
#include <cctype>

std::vector<Classification> Classifier::classify(const ResultSet& result) {
    std::vector<Classification> classifications;
    
    // Check each column name
    for (const auto& colName : result.columnNames) {
        if (isEmailColumn(colName)) {
            classifications.push_back({colName, "PII.Email"});
        } else if (isPhoneColumn(colName)) {
            classifications.push_back({colName, "PII.Phone"});
        }
    }
    
    return classifications;
}

bool Classifier::isEmailColumn(const std::string& columnName) {
    std::string lower = columnName;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    return lower.find("email") != std::string::npos;
}

bool Classifier::isPhoneColumn(const std::string& columnName) {
    std::string lower = columnName;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    return lower.find("phone") != std::string::npos;
}
