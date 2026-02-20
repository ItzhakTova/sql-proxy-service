/**
 * SQL Proxy Service - Main Orchestrator
 * 
 * Orchestrates all components in the request pipeline:
 * 1. Parse CLI arguments (username, SQL)
 * 2. Validate user (UserManager)
 * 3. Parse SQL (SQLParser)
 * 4. Evaluate policies (PolicyEngine)
 * 5. Execute query if allowed (DatabaseConnector)
 * 6. Classify PII (Classifier)
 * 7. Audit log (AuditLogger)
 * 8. Output results
 * 
 * Design Philosophy:
 * - Fail fast on initialization errors
 * - Always audit log before exit (even on errors)
 * - Clear error messages for debugging
 * - Explicit decision tracking for transparency
 */

#include "UserManager.h"
#include "SQLParser.h"
#include "PolicyEngine.h"
#include "DatabaseConnector.h"
#include "Classifier.h"
#include "AuditLogger.h"
#include "types.h"

#include <iostream>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <algorithm>
#include <cctype>

// Helper function to get environment variable with default
std::string getEnvOrDefault(const char* name, const char* defaultValue) {
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string(defaultValue);
}

// Helper function to print usage
void printUsage(const char* programName) {
    std::cerr << "Usage: " << programName << " <username> \"<SQL statement>\"\n";
    std::cerr << "Example: " << programName << " admin \"SELECT * FROM customers\"\n";
}

// Helper function to print result set in readable format
void printResultSet(const ResultSet& result, const std::string& statementType) {
    if (result.rows.empty()) {
        // Non-SELECT statements (INSERT/UPDATE/DELETE/CREATE/ALTER/DROP)
        // or SELECT with no matching rows
        if (statementType == "SELECT") {
            std::cout << "Query executed successfully. No rows returned.\n";
        } else {
            std::cout << "Statement executed successfully.\n";
        }
        return;
    }
    
    std::cout << "\n=== Query Results ===\n";
    std::cout << "Rows returned: " << result.rows.size() << "\n\n";
    
    // Print column headers
    for (size_t i = 0; i < result.columnNames.size(); ++i) {
        std::cout << std::setw(20) << std::left << result.columnNames[i];
        if (i < result.columnNames.size() - 1) std::cout << " | ";
    }
    std::cout << "\n";
    
    // Print separator
    for (size_t i = 0; i < result.columnNames.size(); ++i) {
        std::cout << std::string(20, '-');
        if (i < result.columnNames.size() - 1) std::cout << "-+-";
    }
    std::cout << "\n";
    
    // Print rows
    for (const auto& row : result.rows) {
        for (size_t i = 0; i < result.columnNames.size(); ++i) {
            const std::string& colName = result.columnNames[i];
            auto it = row.columns.find(colName);
            std::string value = (it != row.columns.end()) ? it->second : "NULL";
            std::cout << std::setw(20) << std::left << value;
            if (i < result.columnNames.size() - 1) std::cout << " | ";
        }
        std::cout << "\n";
    }
    std::cout << "\n";
}

// Helper function to print PII classifications
void printClassifications(const std::vector<Classification>& classifications) {
    if (classifications.empty()) {
        std::cout << "No PII detected in results.\n";
        return;
    }
    
    std::cout << "=== PII Classifications ===\n";
    for (const auto& cls : classifications) {
        std::cout << "  - Column '" << cls.columnName << "': " 
                  << cls.classification << "\n";
    }
    std::cout << "\n";
}

int main(int argc, char* argv[]) {
    // Step 1: Parse CLI arguments
    if (argc != 3) {
        printUsage(argv[0]);
        
        // Audit log invalid arguments (using placeholders)
        try {
            AuditLogger auditLogger("/var/log/sql-proxy/audit.log");
            AuditRecord auditRecord;
            auditRecord.timestamp = std::time(nullptr);
            auditRecord.username = (argc > 1) ? argv[1] : "INVALID";
            auditRecord.sqlStatement = (argc > 2) ? argv[2] : "MISSING";
            auditRecord.decision = "DENY";
            auditRecord.reason = "Invalid number of arguments";
            auditLogger.log(auditRecord);
        } catch (...) {
            // Can't log, continue with error message
        }
        
        return 1;
    }
    
    std::string username = argv[1];
    std::string sql = argv[2];
    
    // Validate inputs are not empty
    if (username.empty() || sql.empty()) {
        std::cerr << "ERROR: Username and SQL cannot be empty\n";
        
        try {
            AuditLogger auditLogger("/var/log/sql-proxy/audit.log");
            AuditRecord auditRecord;
            auditRecord.timestamp = std::time(nullptr);
            auditRecord.username = username.empty() ? "EMPTY" : username;
            auditRecord.sqlStatement = sql.empty() ? "EMPTY" : sql;
            auditRecord.decision = "DENY";
            auditRecord.reason = "Empty username or SQL statement";
            auditLogger.log(auditRecord);
        } catch (...) {
            // Can't log, continue
        }
        
        return 1;
    }
    
    // Step 2: Read environment variables for database connection
    std::string dbHost = getEnvOrDefault("DB_HOST", "db");
    std::string dbUser = getEnvOrDefault("DB_USER", "root");
    std::string dbPassword = getEnvOrDefault("DB_PASSWORD", "root");
    std::string dbName = getEnvOrDefault("DB_NAME", "sqlproxy");
    
    // Prepare audit record (will be populated throughout pipeline)
    AuditRecord auditRecord;
    auditRecord.timestamp = std::time(nullptr);
    auditRecord.username = username;
    auditRecord.sqlStatement = sql;
    auditRecord.decision = "DENY";  // Default to DENY, change to ALLOW if successful
    auditRecord.reason = "";
    
    try {
        // Step 3: Initialize all components
        // Note: Initialize AuditLogger first so it's available for all error paths
        AuditLogger auditLogger("/var/log/sql-proxy/audit.log");
        
        // Initialize remaining components (may throw if config files missing)
        UserManager userManager("/etc/sql-proxy/users.txt");
        SQLParser sqlParser;
        PolicyEngine policyEngine("/etc/sql-proxy/policies.txt");
        DatabaseConnector dbConnector(dbHost, dbUser, dbPassword, dbName);
        Classifier classifier;
        
        // Step 4: Validate user
        try {
            userManager.validateUser(username);
            // User is valid and active, continue
        } catch (const std::exception& e) {
            auditRecord.decision = "DENY";
            auditRecord.reason = std::string("User validation failed: ") + e.what();
            auditLogger.log(auditRecord);
            std::cerr << "ERROR: " << auditRecord.reason << "\n";
            return 1;
        }
        
        // Step 5: Parse SQL statement
        Query query = sqlParser.parse(sql);
        if (!query.parseSuccess) {
            auditRecord.decision = "DENY";
            auditRecord.reason = "SQL parsing failed: " + query.parseError;
            auditLogger.log(auditRecord);
            std::cerr << "ERROR: " << auditRecord.reason << "\n";
            return 1;
        }
        
        // Validate that query has tables (security: prevent policy bypass)
        if (query.tables.empty()) {
            auditRecord.decision = "DENY";
            auditRecord.reason = "SQL parsing failed: No tables found in query";
            auditLogger.log(auditRecord);
            std::cerr << "ERROR: " << auditRecord.reason << "\n";
            return 1;
        }
        
        // Step 6: Evaluate policies for all tables in query
        // Note: ANY table blocked = entire query blocked
        // Note: SQLParser returns UPPERCASE table names, but policies use lowercase
        //       Convert to lowercase for case-insensitive matching
        bool allTablesAllowed = true;
        std::string denyReason = "";
        
        for (const auto& table : query.tables) {
            // Convert table name to lowercase for policy matching
            std::string tableLower = table;
            std::transform(tableLower.begin(), tableLower.end(), tableLower.begin(),
                [](unsigned char c){ return std::tolower(c); });
            
            PolicyEngine::Decision decision = policyEngine.evaluate(username, tableLower);
            
            if (decision.action == "DENY") {
                allTablesAllowed = false;
                denyReason = decision.reason + " (table: " + table + ")";
                break;  // Stop checking, one DENY is enough
            }
        }
        
        if (!allTablesAllowed) {
            auditRecord.decision = "DENY";
            auditRecord.reason = "Policy evaluation: " + denyReason;
            auditLogger.log(auditRecord);
            std::cerr << "ERROR: Access denied - " << denyReason << "\n";
            return 1;
        }
        
        // Step 7: Execute query (only if all policies allowed)
        ResultSet result = dbConnector.execute(sql);
        
        if (!result.success) {
            auditRecord.decision = "DENY";
            auditRecord.reason = "Query execution failed: " + result.error;
            auditLogger.log(auditRecord);
            std::cerr << "ERROR: " << auditRecord.reason << "\n";
            return 1;
        }
        
        // Step 8: Classify PII in results (only on successful query)
        std::vector<Classification> classifications = classifier.classify(result);
        auditRecord.classifications = classifications;
        
        // Step 9: Update audit record for successful execution
        auditRecord.decision = "ALLOW";
        auditRecord.reason = "Query executed successfully";
        
        // Step 10: Always audit log before exit
        auditLogger.log(auditRecord);
        
        // Step 11: Output results to stdout
        std::cout << "\n=== SQL Proxy Service ===\n";
        std::cout << "User: " << username << "\n";
        std::cout << "Statement Type: " << query.statementType << "\n";
        std::cout << "Status: SUCCESS\n";
        
        printResultSet(result, query.statementType);
        printClassifications(classifications);
        
        return 0;
        
    } catch (const std::exception& e) {
        // Catch any unexpected errors during initialization or execution
        auditRecord.decision = "DENY";
        auditRecord.reason = std::string("System error: ") + e.what();
        
        // Try to log audit (may fail if AuditLogger not initialized)
        try {
            AuditLogger auditLogger("/var/log/sql-proxy/audit.log");
            auditLogger.log(auditRecord);
        } catch (...) {
            // Can't log, print to stderr
            std::cerr << "WARNING: Could not write audit log\n";
        }
        
        std::cerr << "ERROR: " << auditRecord.reason << "\n";
        return 1;
    }
}
