/*
 * Shared Data Structures
 * Core types used across all components
 */
#pragma once

#include <string>
#include <vector>
#include <map>
#include <ctime>

/// Parsed SQL query with metadata
struct Query {
    std::string rawSQL;                    // Original SQL statement
    std::string statementType;             // SELECT, INSERT, UPDATE, DELETE, CREATE, ALTER, DROP
    std::vector<std::string> tables;       // Tables involved in query
    std::vector<std::string> columns;      // Columns involved (for SELECT)
    bool parseSuccess;                     // Whether parsing succeeded
    std::string parseError;                // Error message if parsing failed
};

// Represents an authenticated user
struct User {
    std::string username;                  // Login name
    bool active;                           // Whether user is active (from users.txt)
};

// Represents a single access control policy rule
struct PolicyRule {
    std::string resource;                  // Table name or "*" for all
    std::string user;                      // Username this rule applies to
    std::string action;                    // "ALLOW" or "BLOCK"
    int specificity;                       // Priority: higher = more specific (overrides lower)
};

// Represents a single row in a result set
struct ResultRow {
    std::map<std::string, std::string> columns;  // column_name -> value mapping
};

// Represents a complete database query result
struct ResultSet {
    std::vector<std::string> columnNames;  // Ordered list of column names
    std::vector<ResultRow> rows;           // All result rows
    bool success;                          // Whether query succeeded
    std::string error;                     // Error message if !success
};

// Represents a PII classification for a column
struct Classification {
    std::string columnName;                // Name of the column
    std::string classification;            // Type: "PII.Email", "PII.Phone", etc.
};

// Represents a complete audit log entry
struct AuditRecord {
    std::time_t timestamp;                 // When the query was executed
    std::string username;                  // Which user ran it
    std::string sqlStatement;              // The SQL they tried to execute
    std::string decision;                  // "ALLOW" or "DENY"
    std::string reason;                    // Why (policy rule, user not found, etc.)
    std::vector<Classification> classifications;  // PII columns in result
};
