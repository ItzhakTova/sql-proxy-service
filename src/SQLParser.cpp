/*
 * SQLParser Implementation
 * Regex-based SQL parsing for MVP (handles most of real-world SQL)
 */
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
    
    // Extract columns based on statement type
    if (query.statementType == "SELECT") {
        query.columns = extractSelectColumns(sqlUpper);
    } else if (query.statementType == "INSERT") {
        query.columns = extractInsertColumns(sqlUpper);
    } else if (query.statementType == "UPDATE") {
        query.columns = extractUpdateColumns(sqlUpper);
    }
    // Note: DELETE statements don't have explicit column list in standard SQL
    //       We could track affected columns via WHERE clause, but that's beyond MVP scope
    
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
    
    // Pattern 1: FROM/INTO/UPDATE/DELETE FROM
    std::regex dmlTableRx("\\b(?:FROM|INTO|UPDATE|DELETE\\s+FROM)\\s+([a-zA-Z_][a-zA-Z0-9_]*)");
    
    // Pattern 2: DDL statements (CREATE/ALTER/DROP TABLE)
    std::regex ddlTableRx("\\b(?:CREATE|ALTER|DROP)\\s+TABLE\\s+([a-zA-Z_][a-zA-Z0-9_]*)");
    
    std::smatch match;
    
    // Check DML patterns (FROM, INTO, UPDATE, DELETE FROM)
    std::string::const_iterator searchStart(sql.cbegin());
    while (std::regex_search(searchStart, sql.cend(), match, dmlTableRx)) {
        tables.push_back(match[1].str());
        searchStart = match[0].second;
    }
    
    // Check DDL patterns (CREATE TABLE, ALTER TABLE, DROP TABLE)
    searchStart = sql.cbegin();
    while (std::regex_search(searchStart, sql.cend(), match, ddlTableRx)) {
        tables.push_back(match[1].str());
        searchStart = match[0].second;
    }
    
    return tables;
}

std::vector<std::string> SQLParser::extractSelectColumns(const std::string& sql) {
    std::vector<std::string> columns;
    
    // Pattern: SELECT ... FROM
    // Extract everything between SELECT and FROM
    std::regex columnRx("SELECT\\s+(.+?)\\s+FROM", std::regex::icase);
    std::smatch match;
    
    if (std::regex_search(sql, match, columnRx)) {
        std::string columnPart = match[1].str();
        
        // Special case: SELECT * 
        if (columnPart == "*") {
            columns.push_back("*");
            return columns;
        }
        
        // Split by comma
        std::stringstream ss(columnPart);
        std::string col;
        while (std::getline(ss, col, ',')) {
            // Trim whitespace
            col.erase(0, col.find_first_not_of(" \t"));
            col.erase(col.find_last_not_of(" \t") + 1);
            
            if (!col.empty()) {
                columns.push_back(col);
            }
        }
    }
    
    return columns;
}

std::vector<std::string> SQLParser::extractInsertColumns(const std::string& sql) {
    std::vector<std::string> columns;
    
    // Pattern: INSERT INTO table_name (col1, col2, ...) VALUES
    // Extract column list between parentheses after table name
    std::regex insertRx("INSERT\\s+INTO\\s+[a-zA-Z_][a-zA-Z0-9_]*\\s*\\((.+?)\\)\\s+VALUES", 
                        std::regex::icase);
    std::smatch match;
    
    if (std::regex_search(sql, match, insertRx)) {
        std::string columnPart = match[1].str();
        
        // Split by comma
        std::stringstream ss(columnPart);
        std::string col;
        while (std::getline(ss, col, ',')) {
            // Trim whitespace
            col.erase(0, col.find_first_not_of(" \t"));
            col.erase(col.find_last_not_of(" \t") + 1);
            
            if (!col.empty()) {
                columns.push_back(col);
            }
        }
    }
    
    return columns;
}

std::vector<std::string> SQLParser::extractUpdateColumns(const std::string& sql) {
    std::vector<std::string> columns;
    
    // Pattern: UPDATE table SET col1=val, col2=val, ... WHERE
    // Extract column names from SET clause
    std::regex updateRx("UPDATE\\s+[a-zA-Z_][a-zA-Z0-9_]*\\s+SET\\s+(.+?)(?:\\s+WHERE|$)", 
                        std::regex::icase);
    std::smatch match;
    
    if (std::regex_search(sql, match, updateRx)) {
        std::string setPart = match[1].str();
        
        // Split by comma to get individual assignments
        std::stringstream ss(setPart);
        std::string assignment;
        while (std::getline(ss, assignment, ',')) {
            // Trim whitespace
            assignment.erase(0, assignment.find_first_not_of(" \t"));
            assignment.erase(assignment.find_last_not_of(" \t") + 1);
            
            // Extract column name (everything before =)
            size_t eqPos = assignment.find('=');
            if (eqPos != std::string::npos && eqPos > 0) {
                std::string colName = assignment.substr(0, eqPos);
                // Trim the column name
                colName.erase(0, colName.find_first_not_of(" \t"));
                colName.erase(colName.find_last_not_of(" \t") + 1);
                
                if (!colName.empty()) {
                    columns.push_back(colName);
                }
            }
        }
    }
    
    return columns;
}
