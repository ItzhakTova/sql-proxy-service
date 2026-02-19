#pragma once

#include "types.h"
#include <string>

class AuditLogger {
public:
    AuditLogger(const std::string& logFile);
    
    // Log an audit record
    void log(const AuditRecord& record);
    
private:
    std::string m_logFile;
};
