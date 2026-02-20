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
        m_connection = m_driver->connect(m_host, m_user, m_password);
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
        sql::ResultSet* res = stmt->executeQuery(sql);
        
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
        
        result.success = true;
        delete res;
        delete stmt;
        
    } catch (sql::SQLException& e) {
        result.error = e.what();
    }
    
    return result;
}
