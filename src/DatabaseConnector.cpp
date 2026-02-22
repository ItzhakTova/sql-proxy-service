/*
 * DatabaseConnector Implementation
 * Executes SQL queries against MySQL database
 */
#include "DatabaseConnector.h"
#include <sstream>

DatabaseConnector::DatabaseConnector(
    const std::string& host, const std::string& user,
    const std::string& password, const std::string& database)
    : m_host(host), m_user(user), m_password(password), 
      m_database(database), m_driver(nullptr), m_connection(nullptr) {
    connect();
}

DatabaseConnector::~DatabaseConnector() {
    if (m_connection) {
        try {
            m_connection->close();
        } catch (...) {}
        delete m_connection;
    }
    // Note: m_driver is a singleton managed by MySQL Connector/C++
    // We should NOT delete it (destructor is protected)
}

void DatabaseConnector::connect() {
    try {
        m_driver = sql::mysql::get_mysql_driver_instance();
        
        // Build connection string: tcp://host:port
        std::string connStr = "tcp://" + m_host + ":3306";
        m_connection = m_driver->connect(connStr, m_user, m_password);
        m_connection->setSchema(m_database);
    } catch (sql::SQLException& e) {
        throw std::runtime_error(std::string("Database connection failed: ") + e.what());
    }
}

bool DatabaseConnector::isConnected() const {
    return m_connection != nullptr;
}

ResultSet DatabaseConnector::execute(const std::string& sql) {
    ResultSet result;
    result.success = false;
    
    if (!isConnected()) {
        result.error = "Database not connected";
        return result;
    }
    
    try {
        sql::Statement* stmt = m_connection->createStatement();
        
        // Detect statement type: SELECT returns result set, others don't
        // Use execute() which handles both cases
        bool hasResultSet = stmt->execute(sql);
        
        if (hasResultSet) {
            // SELECT query - fetch result set
            sql::ResultSet* res = stmt->getResultSet();
            
            // Get column names
            sql::ResultSetMetaData* meta = res->getMetaData();
            unsigned int colCount = meta->getColumnCount();
            
            for (unsigned int i = 1; i <= colCount; ++i) {
                result.columnNames.push_back(meta->getColumnName(i));
            }
            
            // Fetch rows
            while (res->next()) {
                ResultRow row;
                for (unsigned int i = 1; i <= colCount; ++i) {
                    row.columns[result.columnNames[i-1]] = res->getString(i);
                }
                result.rows.push_back(row);
            }
            
            delete res;
        } else {
            // INSERT/UPDATE/DELETE/CREATE/ALTER/DROP - no result set
            // Get affected rows count
            int affectedRows = stmt->getUpdateCount();
            
            // Return empty result set with success=true
            // Note: affectedRows information is lost in current ResultSet structure
            // but execution succeeded (could enhance ResultSet to include this)
            result.columnNames.clear();
            result.rows.clear();
        }
        
        result.success = true;
        delete stmt;
        
    } catch (sql::SQLException& e) {
        result.error = e.what();
    }
    
    return result;
}
