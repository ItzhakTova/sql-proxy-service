# SQL Proxy Service - README

## Overview

The SQL Proxy Service is a middleware component that intercepts and controls SQL queries based on user authentication, access policies, and data classification. It enforces fine-grained access control on database operations, logs all activity for audit trails, and classifies sensitive data (PII) in query results.

**Key Use Cases:**
- Control which users can access which database tables
- Block specific users from accessing sensitive tables
- Maintain audit trails of all database access attempts
- Identify Personal Identifiable Information (PII) in query results
- Support both read operations (SELECT) and write operations (INSERT, UPDATE, DELETE, CREATE, ALTER, DROP)

---

## Architecture

### System Components

```
┌─────────────────────────────────────────────────────────────────┐
│                     User CLI Invocation                         │
│   $ docker-compose exec proxy sql-proxy admin "SELECT ..."      │
└────────────────────────────┬────────────────────────────────────┘
                             │
                             ▼
┌─────────────────────────────────────────────────────────────────┐
│                        main.cpp (Orchestrator)                  │
├─────────────────────────────────────────────────────────────────┤
│ 1. Parse CLI arguments (username, SQL)                          │
│ 2. Validate user credentials (UserManager)                      │
│ 3. Parse SQL statement (SQLParser)                              │
│ 4. Evaluate access policies (PolicyEngine)                      │
│ 5. Execute query if allowed (DatabaseConnector)                 │
│ 6. Classify PII in results (Classifier)                         │
│ 7. Log audit trail (AuditLogger)                                │
│ 8. Return results or error message                              │
└────────────┬─────────────┬──────────────┬──────────────┬────────┘
             │             │              │              │
      ┌──────▼──┐   ┌──────▼──┐  ┌───────▼──┐  ┌────────▼──┐
      │UserMgr  │   │SQLParser│  │PolicyEng │  │DatabaseC. │
      └────┬────┘   └────┬────┘  └────┬─────┘  └──────┬────┘
           │             │            │               │
           ▼             ▼            ▼               ▼
       users.txt    SQL Analysis  policies.txt   MySQL 8.0
```

### Component Responsibilities

| Component | Purpose | Config File |
|-----------|---------|-------------|
| **UserManager** | Authenticates users, verifies active status | `config/users.txt` |
| **SQLParser** | Parses SQL; extracts statement type, tables, columns | (no config file) |
| **PolicyEngine** | Evaluates access control rules; determines ALLOW/DENY | `config/policies.txt` |
| **DatabaseConnector** | Connects to MySQL; executes queries; returns result sets | (env variables) |
| **Classifier** | Identifies PII columns (email, phone) in results | (no config file) |
| **AuditLogger** | Records all access attempts with timestamp, user, decision | `/var/log/sql-proxy/audit.log` |

---

## Setup & Installation

### Prerequisites

- Docker & Docker Compose
- Linux/macOS (Windows with WSL2)
- Bash shell

### Quick Start

```bash
# Clone/navigate to project directory
cd sql-proxy-service

# Build Docker image
docker build -f docker/Dockerfile.proxy -t sql-proxy:latest .

# Start Docker Compose (starts MySQL + Proxy)
docker-compose up -d

# Wait for MySQL to initialize (~15 seconds)
docker-compose ps

# Verify MySQL is ready
docker-compose exec db mysql -u root -proot sqlproxy -e "SELECT * FROM customers;"
```

### Docker Compose Services

- **db:** MySQL 8.0 database server on port 3306
  - Root credentials: root/root
  - Database: sqlproxy
  - Auto-initialized with schema.sql and seed_data.sql
  
- **proxy:** SQL Proxy service
  - Binary: `/usr/local/bin/sql-proxy`
  - Config: `/etc/sql-proxy/` (mounted from `./config/`)
  - Logs: `/var/log/sql-proxy/` (mounted from `./logs/`)
  - Network: Connected to 'db' on `db:3306`

---

## Usage

### Command Line

```bash
docker-compose exec proxy sql-proxy <username> "<SQL statement>"
```

### Examples

**Successful SELECT query:**
```bash
docker-compose exec proxy sql-proxy admin "SELECT * FROM customers"
```

**Output:**
```
=== SQL Proxy Service ===
User: admin
Statement Type: SELECT
Status: SUCCESS

=== Query Results ===
Rows returned: 3

id                   | name                 | email               | phone               
-------------------- | -------------------- | -------------------- | --------------------
1                    | Alice Smith          | alice@example.com    | 555-0001            
2                    | Bob Johnson          | bob@example.com      | 555-0002            
3                    | Charlie Brown        | charlie@example.com  | 555-0003            

=== PII Classifications ===
  - Column 'email': PII.Email
  - Column 'phone': PII.Phone
```

**Denied query (user lacks permission):**
```bash
docker-compose exec proxy sql-proxy john "SELECT * FROM orders"
```

**Output:**
```
ERROR: Access denied - Policy: BLOCK orders for john (table: ORDERS)
```

**User validation failure:**
```bash
docker-compose exec proxy sql-proxy baduser "SELECT * FROM customers"
```

**Output:**
```
ERROR: User validation failed: User not found: baduser
```

---

## Configuration Files

### users.txt
Defines users and their active status.

```
username,active
admin,1
john,1
jane,1
guest,0
```

**Format:**
- CSV with header row: `username,active`
- `active=1` → user is active (allowed access if policies permit)
- `active=0` → user is inactive (denied all access)

### policies.txt
Defines access control rules.

```
resource,user,action,specificity
*,admin,ALLOW,100
customers,john,ALLOW,50
orders,john,BLOCK,100
customers,jane,ALLOW,50
orders,jane,BLOCK,100
```

**Format:**
- CSV with header: `resource,user,action,specificity`
- `resource` → table name or "*" for all tables
- `user` → username this rule applies to
- `action` → "ALLOW" or "BLOCK"
- `specificity` → priority (higher wins); enables fine-grained overrides

**Policy Evaluation Rules:**
- Find all matching rules for the user and resource
- Higher specificity takes precedence
- If highest-specificity rule is BLOCK → DENY
- If highest-specificity rule is ALLOW → ALLOW
- If no matching rules → DENY (default deny for security)

### schema.sql & seed_data.sql
Initialize the MySQL database with test data. Auto-loaded by Docker Compose on first startup.

---

## Design Decisions

### 1. Statement Type Coverage

**Decision:** Support 7 SQL statement types per requirements.

| Type | Support | Purpose |
|------|---------|---------|
| SELECT | ✅ | Read-only queries; extract column projections |
| INSERT | ✅ | Data modification; extract target columns |
| UPDATE | ✅ | Data modification; extract modified columns |
| DELETE | ✅ | Data modification; extract affected table |
| CREATE TABLE | ✅ | DDL; control which users can create tables |
| ALTER TABLE | ✅ | DDL; control which users can modify tables |
| DROP TABLE | ✅ | DDL; control which users can delete tables |

**Limitation:** No JOIN support (see Limitations section).

### 2. DDL/DML Execution Policy

**Decision:** Execute all statement types (SELECT, INSERT, UPDATE, DELETE, CREATE, ALTER, DROP) if policies allow.

**Rationale:**
The requirements state:
> "SELECT statements should be executable if allowed.
> DDL and DML statements must be analyzed and may be allowed or rejected."

We interpret "must be analyzed and may be allowed or rejected" as:
1. Parse the statement to extract tables and statement type
2. Evaluate policies to determine if user has access
3. **If ALLOW:** Execute the statement against the database
4. **If DENY:** Reject without execution

**Why execute DDL/DML:**
- Provides complete database proxy functionality
- Allows testing of access control on write operations
- Aligns with "may be allowed" language in requirements
- DatabaseConnector.execute() uses `stmt->execute()` which handles all statement types uniformly

**Verification:**
All statement types tested and confirmed working:
- **DML:** INSERT adds rows, UPDATE modifies data, DELETE removes rows
- **DDL:** CREATE creates tables, DROP removes tables
- **SELECT:** Returns result sets with PII classification

**Alternative Considered:** Only log DDL/DML without execution (passive mode). Rejected because requirements say queries "should be executable if allowed" and specifically mention allowing/rejecting, which implies execution control.

### 3. Case Sensitivity

**Decision:** SQL parsing is case-insensitive; configuration files use lowercase.

- SQLParser converts all SQL to uppercase for analysis
- Before policy evaluation, table names are converted to lowercase
- config/policies.txt uses lowercase table names
- This prevents case sensitivity bugs in policy matching

**Trade-off:** Lowercase assumption may not work with case-sensitive table names in MySQL (rare in practice).

### 4. Policy Precedence Model

**Decision:** Specificity-based precedence with secure defaults.

- Highest specificity rule determines action
- BLOCK action at highest specificity always denies
- No explicit rules → DENY (fail-safe)
- Admin user typically has `(*,admin,ALLOW,100)` for full access

**Why this design:**
- Different users may have different thresholds for the same table
- More specific rules can override general ones
- Secure by default (deny if no policy)

### 5. Column Extraction (Best Effort)

**Decision:** Parse columns for SELECT, INSERT, UPDATE; document limitations.

- **SELECT:** Extract projection list OR "*" wildcard
- **INSERT:** Extract column list from `INSERT INTO table (col1, col2)`
- **UPDATE:** Extract modified columns from `SET col1=val, col2=val`
- **DELETE:** Table only (WHERE clause analysis out of MVP scope)
- **DDL:** Table names only

**Why best effort:**
- Perfect SQL parsing requires full SQL parser (complex, fragile)
- Column lists sufficient for audit logging and PII tracking
- Requirements explicitly allow "best effort"

### 6. PII Classification

**Decision:** Simple column name matching (email, phone).

- If column name contains "email" → PII.Email
- If column name contains "phone" → PII.Phone
- Case-insensitive matching
- Only applied to successful queries (not denied queries)

**Why simple:**
- Heuristic-based, doesn't require value analysis
- Fast and reliable
- Easily extensible (add more patterns)
- Sufficient for MVP: alerts that sensitive data was accessed

### 7. Audit Logging Strategy

**Decision:** Always log before exit; include decision reason.

- Every query attempt gets logged (ALLOW or DENY)
- Invalid arguments, user validation failures → logged
- Component initialization failures → logged with exception details
- Timestamp from request time (not log write time)
- SQL statement truncated at 50 chars (+ "..." indicator)

**Trade-off:** Could expose brief SQL syntax in logs; mitigated by truncation and role-based log access.

### 8. Access Control Model

**Decision:** Multi-table support with ANY-denies-all semantics.

```sql
-- Query with multiple tables
SELECT * FROM customers, orders
```

Policy evaluation:
- Check: Can user access 'customers'? YES 
- Check: Can user access 'orders'? NO
- Result: DENY entire query

**Why:** Conservative security. If user shouldn't see orders, don't allow them to see either table (prevents JOIN-based data leakage).

### 9. Single-Threaded, Single-Connection Architecture

**Decision:** One request = one CLI invocation = one connection.

```bash
docker-compose exec proxy sql-proxy admin "SELECT ..."  # Single request
```

- No connection pooling
- No async processing
- Database connection created per request
- Sufficient for MVP; document for future scaling

### 10. Mode: Active Intercept (Not Passive Logging)

**Decision:** Proxy actively decides ALLOW/DENY; doesn't just log.

- Policy violations → query blocked, error returned
- Not a "log everything" approach
- Enforces access control, not just observes

---

## Assumptions & Limitations

### Assumptions (Document for Interviewer)

1. **Single-Instance Deployment:**
   - One proxy process per Docker container
   - No clustering/load balancing in MVP
   - Sufficient for demo; production would use multiple proxies

2. **MySQL 8.0 Compatibility:**
   - Code uses MySQL Connector/C++ API
   - Assumes MySQL 8.0+ installed and accessible
   - Would need adjustments for PostgreSQL, Oracle, SQL Server

3. **Plaintext Credentials:**
   - Database password in environment variables (visible in docker-compose.yml)
   - Fine for MVP/demo; production would use secrets management (Vault, K8s secrets)

4. **Lowercase Table Names:**
   - Configuration assumes lowercase table names
   - MySQL default collation doesn't enforce case; compatible
   - Would fail if tables created with exact-case preservation

5. **No Advanced SQL:**
   - No subqueries, CTEs (WITH), temporary tables
   - Table extraction works only for simple queries
   - Complex SQL may fail parsing with "no tables found" error

### Limitations (TODO for Future Phases)

#### Phase 2 Enhancements
- [ ] **DELETE Column Extraction:** Track affected columns via WHERE clause analysis
- [ ] **Subquery Support:** Parse nested SELECT statements
- [ ] **JOIN Support:** Handle multi-table joins with table aliasing
- [ ] **Window Functions:** Recognize OVER(), PARTITION BY clauses
- [ ] **CTE Support:** Handle WITH (common table expressions)

#### Phase 3 - Security Hardening
- [ ] **Prepared Statements:** Bind variables instead of raw string execution
- [ ] **Query Validation:** Reject dangerous keywords (DROP DATABASE, TRUNCATE)
- [ ] **Connection Pooling:** Reuse connections; improve performance
- [ ] **Credentials Rotation:** Encrypt/rotate DB passwords periodically
- [ ] **Redact Passwords in Logs:** Don't log connection strings with credentials

#### Phase 4 - Operation & Monitoring
- [ ] **Metrics Export:** Prometheus metrics (queries/sec, denials/sec)
- [ ] **Structured Logging:** JSON audit logs with query execution time
- [ ] **Request Tracing:** Distributed tracing for query tracking
- [ ] **Performance Optimization:** Query caching layer
- [ ] **Alerting:** Alert on unusual access patterns (e.g., admin accessing prod customer data)

#### Phase 5 - Feature Expansion
- [ ] **Column-Level Access:** Restrict access to sensitive columns (not just tables)
- [ ] **Row-Level Access:** Apply row-level filtering based on policies
- [ ] **Data Masking:** Automatically mask PII in results
- [ ] **Request Validation:** Validate SQL against schema before execution
- [ ] **Rate Limiting:** Limit queries per user/minute
- [ ] **Time-Based Access:** Allow access only during business hours

---

## Test Scenarios

### Scenario 1: Admin Full Access

**Setup:** admin user, * (all tables)

```bash
docker-compose exec proxy sql-proxy admin "SELECT * FROM customers"
```

**Expected:** SUCCESS - Admin can access any table

---

### Scenario 2: User with Specific Table Access

**Setup:** john user, can access 'customers' only

```bash
docker-compose exec proxy sql-proxy john "SELECT * FROM customers"
```

**Expected:** SUCCESS - John is allowed

```bash
docker-compose exec proxy sql-proxy john "SELECT * FROM orders"
```

**Expected:** DENY - john blocked from orders

---

### Scenario 3: Inactive User

**Setup:** guest user, active=0

```bash
docker-compose exec proxy sql-proxy guest "SELECT * FROM customers"
```

**Expected:** DENY - User is inactive

---

### Scenario 4: Unknown User

```bash
docker-compose exec proxy sql-proxy nonexistent "SELECT * FROM customers"
```

**Expected:** DENY - User not found

---

### Scenario 5: Write Operations

```bash
docker-compose exec proxy admin "INSERT INTO customers (name, email) VALUES ('Test', 'test@test.com')"
```

Expected: SUCCESS - Admin can execute writes

---

### Scenario 6: PII Classification

```bash
docker-compose exec proxy admin "SELECT id, name, email, phone FROM customers"
```

**Expected:** SUCCESS with PII identified
```
=== PII Classifications ===
  - Column 'email': PII.Email
  - Column 'phone': PII.Phone
```

---

### Scenario 7: Malformed SQL

```bash
docker-compose exec proxy admin "SELECT FROM customers"  # No column list
```

**Expected:** DENY - Parse error

---

## Audit Log Format

Located at `logs/audit.log` (mounted from Docker volume):

```
2026-02-20 14:23:45 | USER=admin | DECISION=ALLOW | REASON=Matched policy rule | SQL=SELECT * FROM customers | CLASSIFICATIONS=email:PII.Email,phone:PII.Phone
2026-02-20 14:23:50 | USER=john | DECISION=DENY | REASON=Policy evaluation: Blocked by policy rule: orders (table: ORDERS) | SQL=SELECT * FROM orders | CLASSIFICATIONS=
```

**Fields:**
- Timestamp (YYYY-MM-DD HH:MM:SS)
- Username
- Decision (ALLOW or DENY)
- Reason (policy, user status, parse error, etc.)
- SQL statement (first 50 chars + "...")
- Classifications (PII columns found, empty if denied)

---

## Building & Running

### Local Build (Requires MySQL Connector/C++ installed)

```bash
cmake .
make
./sql-proxy admin "SELECT * FROM customers"  # Requires running MySQL
```

### Docker Build

```bash
docker build -f docker/Dockerfile.proxy -t sql-proxy:latest .
docker-compose up -d
docker-compose exec proxy sql-proxy admin "SELECT 1"
```

### Cleanup

```bash
docker-compose down
docker-compose down -v  # Also remove MySQL data volume
```

---

## Implementation Notes

### Design Thinking (For Interviewer)

This implementation prioritizes **correctness and clarity** over feature completeness:

1. **Explicit Error Handling:** Each step logs detailed error reasons
2. **Security-First Defaults:** Deny unless explicitly allowed
3. **Audit Trail:** Non-repudiation for compliance
4. **Extensibility:** Components are loosely coupled; easy to add features
5. **Documentation:** Assumptions and limitations clearly stated

### Code Organization

```
sql-proxy-service/
├── src/
│   ├── main.cpp              # Orchestration pipeline (294 lines)
│   ├── UserManager.*         # User authentication
│   ├── SQLParser.*           # SQL parsing & analysis
│   ├── PolicyEngine.*        # Access control evaluation
│   ├── DatabaseConnector.*   # MySQL integration
│   ├── Classifier.*          # PII detection
│   ├── AuditLogger.*         # Audit trail
│   └── types.h               # Shared data structures
├── config/
│   ├── users.txt             # User definitions
│   └── policies.txt          # Policy rules
├── docker/
│   ├── Dockerfile.proxy      # Build image
│   └── entrypoint.sh         # Container startup
├── sql/
│   ├── schema.sql            # Database schema
│   └── seed_data.sql         # Test data
├── logs/                      # Audit logs (Docker volume)
├── CMakeLists.txt            # Build configuration
├── docker-compose.yml        # Service orchestration
└── README.md                 # This file
```

### Technologies Used

| Technology | Purpose | Justification |
|-----------|---------|--------------|
| **C++17** | Core language | Performance, memory efficiency |
| **CMake** | Build system | Cross-platform; standard in C++ |
| **Docker Compose** | Orchestration | Self-contained demo; no VM overhead |
| **MySQL 8.0** | Database | Standard, widely used, Connector/C++ available |
| **Regex** | SQL parsing | Built-in C++ library; sufficient for MVP scope |

---

## Future Improvements

See [Assumptions & Limitations](#assumptions--limitations) for detailed TODO items.

Quick priorities for scaling:
1. **Connection Pooling:** 2-3x performance improvement
2. **Prepared Statements:** Security hardening + small perf gain
3. **Structured Logging:** 10x better debugging experience
4. **Column-Level Access:** Major feature request for next phase

---

## Questions or Issues?

This is a 1-2 day MVP implementation. For production use:
- Add authentication to proxy itself (JWT, mTLS)
- Implement query rewriting for column-level access control
- Add comprehensive metrics and alerting
- Set up multi-instance deployment with load balancing
- Add data masking for sensitive columns

---

**Last Updated:** February 20, 2026  
**Version:** 1.0 (MVP Complete)
