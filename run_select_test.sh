#!/usr/bin/env bash
set -euo pipefail

echo "Building csv_sql_query..."
g++ -std=c++17 csv_sql_query.cpp -o csv_sql_query

echo "Running SELECT feature test..."
output=$(printf '%s\n' \
  'SELECT location,temp_max_c FROM weather_data.csv WHERE condition = '\''Sunny'\''' \
  'EXIT' \
  | ./csv_sql_query | tr -d '\r')

echo "$output"

echo "$output" | grep -Fq $'location\ttemp_max_c'
echo "$output" | grep -Fq $'Taipei\t29.0'

echo "SELECT feature test passed."