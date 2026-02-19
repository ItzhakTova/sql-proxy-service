#!/bin/bash

# Wait for MySQL to be ready
echo "Waiting for MySQL to be ready..."
until mysql -h "$DB_HOST" -u "$DB_USER" -p"$DB_PASSWORD" -e "SELECT 1" 2>/dev/null; do
    echo "  Retrying in 2 seconds..."
    sleep 2
done

echo "MySQL is ready!"

# Execute the proxy command passed as arguments
exec sql-proxy "$@"
