/*
 * Classifier - PII Detection
 * Identifies sensitive columns in result sets
 */
#pragma once

#include "types.h"
#include <vector>

/// Detects PII (email, phone) in database results
class Classifier {
public:
    /// Classify sensitive data in result set
    /// @param result database query results
    /// @return vector of PII classifications found
    std::vector<Classification> classify(const ResultSet& result);
    
private:
    bool isEmailColumn(const std::string& columnName);
    bool isPhoneColumn(const std::string& columnName);
};
