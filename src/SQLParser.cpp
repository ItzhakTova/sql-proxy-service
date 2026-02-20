#include "SQLParser.h"
#include <regex>
#include <algorithm>
#include <cctype>
#include <sstream>

Query SQLParser::parse(const std::string& sql) {
    Query query;
    query.rawSQL = sql;
    query.parseSuccess = false;
    
    // Convert to uppercase for analysis
    std::string sqlUpper = sql;
    std::transform(sqlUpper.begin(), sqlUpper.end(), sqlUpper.begin(), ::toupper);
    
    // Get statement type
    query.statementType = getStatementType(sqlUpper);
    
    // Extract tables
    query.tables = extractTableNames(sqlUpper);
    
    // Extract columns (for SELECT)
    if (query.statementType == "SELECT") {
        query.columns = extractColumns(sqlUpper);
    }
    
    query.parseSuccess = !query.statementType.empty() && !query.tables.empty();
    
    // Set error message if parsing failed
    if (!query.parseSuccess && query.statementType != "UNKNOWN") {
        if (query.tables.empty()) {
            query.parseError = "Could not extract table name from " + query.statementType + " statement";
        }
    }
    
    return query;
}

std::string SQLParser::getStatementType(const std::string& sql) {
    // Use regex to find statement type
    std::regex selectRx("^\\s*SELECT");
    std::regex insertRx("^\\s*INSERT");
    std::regex updateRx("^\\s*UPDATE");
    std::regex deleteRx("^\\s*DELETE");
    std::regex createRx("^\\s*CREATE");
    std::regex alterRx("^\\s*ALTER");
    std::regex dropRx("^\\s*DROP");
    
    if (std::regex_search(sql, selectRx)) return "SELECT";
    if (std::regex_search(sql, insertRx)) return "INSERT";
    if (std::regex_search(sql, updateRx)) return "UPDATE";
    if (std::regex_search(sql, deleteRx)) return "DELETE";
    if (std::regex_search(sql, createRx)) return "CREATE";
    if (std::regex_search(sql, alterRx)) return "ALTER";
    if (std::regex_search(sql, dropRx)) return "DROP";
    
    return "UNKNOWN";
}

std::vector<std::string> SQLParser::extractTableNames(const std::string& sql) {
    std::vector<std::string> tables;
    
    // Regex: capture table names after FROM, INTO, UPDATE, or DELETE FROM
    std::regex tableRx("\\b(?:FROM|INTO|UPDATE|DELETE\\s+FROM)\\s+([a-zA-Z_][a-zA-Z0-9_]*)");
    
    std::smatch match;
    std::string::const_iterator searchStart(sql.cbegin());
    
    while (std::regex_search(searchStart, sql.cend(), match, tableRx)) {
        tables.push_back(match[1].str());
        searchStart = match[0].second;
    }
    
    return tables;
}

std::vector<std::string> SQLParser::extractColumns(const std::string& sql) {
    std::vector<std::string> columns;
    
    // Simple extraction: columns between SELECT and FROM
    std::regex columnRx("SELECT\\s+(.+?)\\s+FROM");
    std::smatch match;
    
    if (std::regex_search(sql, match, columnRx)) {
        std::string columnPart = match[1].str();
        
        // Split by comma
        std::stringstream ss(columnPart);
        std::string col;
        while (std::getline(ss, col, ',')) {
            // Trim whitespace
            col.erase(0, col.find_first_not_of(" \t"));
            col.erase(col.find_last_not_of(" \t") + 1);
            columns.push_back(col);
        }
    }
    
    return columns;
}
