#pragma once

#include "types.h"
#include <string>
#include <vector>
#include <regex>

/// Parses SQL statements and extracts metadata
class SQLParser {
public:
    /// Parse SQL statement and extract metadata
    /// @param sql raw SQL statement string
    /// @return Query struct with parsed information
    Query parse(const std::string& sql);
    
    /// Destructor - no dynamic memory to clean up
    ~SQLParser() = default;
    
private:
    /// Extract statement type from uppercase SQL
    /// @param sql uppercase SQL string
    /// @return statement type: SELECT, INSERT, UPDATE, DELETE, CREATE, ALTER, DROP, or UNKNOWN
    std::string getStatementType(const std::string& sql);
    
    /// Extract table names from SQL
    /// @param sql uppercase SQL string
    /// @return vector of table names found
    std::vector<std::string> extractTableNames(const std::string& sql);
    
    /// Extract column names from SELECT query
    /// @param sql uppercase SQL string
    /// @return vector of column names found
    std::vector<std::string> extractColumns(const std::string& sql);
};
