#pragma once

#include "types.h"
#include <string>
#include <mysql_connection.h>
#include <mysql_driver.h>
#include <cppconn/statement.h>
#include <cppconn/resultset.h>
#include <cppconn/metadata.h>

class DatabaseConnector {
public:
    DatabaseConnector(const std::string& host, const std::string& user, 
                     const std::string& password, const std::string& database);
    ~DatabaseConnector();
    
    // Execute query and return result set
    ResultSet execute(const std::string& sql);
    
    // Check if connected
    bool isConnected() const;
    
private:
    std::string m_host, m_user, m_password, m_database;
    sql::Driver* m_driver;
    sql::Connection* m_connection;
    
    void connect();
};
