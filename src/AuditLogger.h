/*
 * AuditLogger - Audit Trail
 * Logs all access attempts for compliance and debugging
 */
#pragma once

#include "types.h"
#include <string>

/// Records audit logs for non-repudiation and compliance
class AuditLogger {
public:
    /// Constructor - initializes log file
    /// @param logFile path to audit log file
    AuditLogger(const std::string& logFile);
    
    /// Log an access attempt (allowed or denied)
    /// @param record AuditRecord with decision and reason
    void log(const AuditRecord& record);
    
private:
    std::string m_logFile;
};
