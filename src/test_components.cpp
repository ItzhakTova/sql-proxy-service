#include "types.h"
#include "UserManager.h"
#include "SQLParser.h"
#include "PolicyEngine.h"
#include "Classifier.h"
#include "AuditLogger.h"
#include "DatabaseConnector.h"
#include <iostream>

int main() {
    std::cout << "=== Component Verification ===" << std::endl;
    
    // 1. UserManager - Can it load and validate?
    try {
        UserManager um("/etc/sql-proxy/users.txt");
        um.validateUser("admin");
        std::cout << "✓ UserManager: Loads and validates admin" << std::endl;
    } catch (const std::exception& e) {
        std::cout << "✗ UserManager failed: " << e.what() << std::endl;
        return 1;
    }
    
    // 2. SQLParser - Can it parse basic SQL?
    {
        SQLParser parser;
        Query q = parser.parse("SELECT * FROM customers");
        // Note: SQLParser converts SQL to uppercase for analysis, so table names are uppercase
        if (q.statementType == "SELECT" && !q.tables.empty() && q.tables[0] == "CUSTOMERS") {
            std::cout << "✓ SQLParser: Parses SELECT correctly" << std::endl;
        } else {
            std::cout << "✗ SQLParser failed" << std::endl;
            std::cout << "  - statementType: '" << q.statementType << "'" << std::endl;
            std::cout << "  - tables.size(): " << q.tables.size() << std::endl;
            if (!q.tables.empty()) std::cout << "  - tables[0]: '" << q.tables[0] << "'" << std::endl;
            return 1;
        }
    }
    
    // 3. PolicyEngine - Can it evaluate?
    try {
        PolicyEngine pe("/etc/sql-proxy/policies.txt");
        auto d = pe.evaluate("john", "orders");
        if (d.action == "DENY") {
            std::cout << "✓ PolicyEngine: john correctly denied from orders" << std::endl;
        } else {
            std::cout << "✗ PolicyEngine: expected DENY, got " << d.action << std::endl;
            return 1;
        }
    } catch (const std::exception& e) {
        std::cout << "✗ PolicyEngine failed: " << e.what() << std::endl;
        return 1;
    }
    
    // 4. Classifier - Can it classify?
    {
        Classifier classifier;
        ResultSet rs;
        rs.columnNames = {"id", "email", "phone"};
        auto classifications = classifier.classify(rs);
        if (classifications.size() >= 2) {
            std::cout << "✓ Classifier: Detects PII columns" << std::endl;
        } else {
            std::cout << "✗ Classifier failed" << std::endl;
            return 1;
        }
    }
    
    // 5. AuditLogger - Can it write?
    try {
        AuditLogger logger("/tmp/audit.log");
        AuditRecord rec;
        rec.timestamp = std::time(nullptr);
        rec.username = "admin";
        rec.sqlStatement = "SELECT * FROM customers";
        rec.decision = "ALLOW";
        rec.reason = "Test";
        logger.log(rec);
        std::cout << "✓ AuditLogger: Writes audit records" << std::endl;
    } catch (const std::exception& e) {
        std::cout << "✗ AuditLogger failed: " << e.what() << std::endl;
        return 1;
    }
    
    // 6. DatabaseConnector - Can it connect and execute?
    try {
        DatabaseConnector db("db", "root", "root", "sqlproxy");
        
        if (!db.isConnected()) {
            std::cout << "✗ DatabaseConnector: Not connected to MySQL" << std::endl;
            return 1;
        }
        
        ResultSet rs = db.execute("SELECT COUNT(*) as cnt FROM customers");
        if (rs.success && !rs.rows.empty()) {
            std::cout << "✓ DatabaseConnector: Connects and executes queries" << std::endl;
        } else {
            std::cout << "✗ DatabaseConnector: Query execution failed" << std::endl;
            return 1;
        }
    } catch (const std::exception& e) {
        std::cout << "✗ DatabaseConnector failed: " << e.what() << std::endl;
        return 1;
    }
    
    std::cout << "\n✓ All components verified successfully!" << std::endl;
    return 0;
}
