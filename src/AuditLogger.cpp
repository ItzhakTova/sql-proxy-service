/*
 * AuditLogger Implementation
 * Writes timestamps, decisions, and reasons to audit log
 */
#include "AuditLogger.h"
#include <fstream>
#include <chrono>
#include <sstream>
#include <iomanip>

AuditLogger::AuditLogger(const std::string& logFile)
    : m_logFile(logFile) {}

void AuditLogger::log(const AuditRecord& record) {
    std::ofstream file(m_logFile, std::ios::app);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open audit log file: " + m_logFile);
    }
    
    // Format timestamp from the record (not current time)
    auto tm = *std::localtime(&record.timestamp);
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    
    // Build log entry
    std::ostringstream logEntry;
    logEntry << oss.str() << " | "
             << "USER=" << record.username << " | "
             << "DECISION=" << record.decision << " | "
             << "REASON=" << record.reason << " | "
             << "SQL=" << (record.sqlStatement.length() > 50 ? record.sqlStatement.substr(0, 50) + "..." : record.sqlStatement) << " | ";
    
    // Add classifications
    logEntry << "CLASSIFICATIONS=";
    for (size_t i = 0; i < record.classifications.size(); ++i) {
        logEntry << record.classifications[i].columnName 
                 << ":" << record.classifications[i].classification;
        if (i < record.classifications.size() - 1) logEntry << ",";
    }
    logEntry << "\n";
    
    file << logEntry.str();
    file.close();
}
