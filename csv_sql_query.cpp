#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <io.h>
#include <stdio.h>
#else
#include <unistd.h>
#endif

static std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

static std::string toUpper(const std::string& s) {
    std::string result = s;
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
        return std::toupper(c);
    });
    return result;
}

static bool isInteractiveTerminal() {
#ifdef _WIN32
    return _isatty(_fileno(stdin)) && _isatty(_fileno(stdout));
#else
    return isatty(fileno(stdin)) && isatty(fileno(stdout));
#endif
}

static std::vector<std::string> splitCsvLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool inQuotes = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];

        if (c == '"') {
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                field.push_back('"');
                ++i;
            } else {
                inQuotes = !inQuotes;
            }
        } else if (c == ',' && !inQuotes) {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(c);
        }
    }

    fields.push_back(field);
    return fields;
}

static bool parseSelectClause(const std::string& selectPart, std::vector<std::string>& selectedFields) {
    std::string expr = trim(selectPart);
    if (expr.empty()) {
        return false;
    }
    if (expr == "*") {
        selectedFields.clear();
        return true;
    }

    std::istringstream ss(expr);
    std::string token;
    while (std::getline(ss, token, ',')) {
        token = trim(token);
        if (token.empty()) {
            return false;
        }
        selectedFields.push_back(token);
    }
    return !selectedFields.empty();
}

static bool parseFromClause(const std::string& fromPart, std::string& fileName) {
    fileName = trim(fromPart);
    return !fileName.empty();
}

static bool parseWhereConditions(const std::string& wherePart,
                                 std::vector<std::pair<std::string, std::string>>& conditions) {
    std::string expr = wherePart;
    std::string upperExpr = toUpper(expr);
    std::vector<std::string> parts;
    size_t start = 0;

    while (true) {
        size_t pos = upperExpr.find(" OR ", start);
        if (pos == std::string::npos) {
            parts.push_back(expr.substr(start));
            break;
        }
        parts.push_back(expr.substr(start, pos - start));
        start = pos + 4;
    }

    for (auto& part : parts) {
        std::string condition = trim(part);
        if (condition.empty()) {
            return false;
        }

        size_t eqPos = condition.find('=');
        if (eqPos == std::string::npos) {
            return false;
        }

        std::string field = trim(condition.substr(0, eqPos));
        std::string value = trim(condition.substr(eqPos + 1));

        if (field.empty() || value.empty()) {
            return false;
        }

        if (value.size() >= 2 && value.front() == '\'' && value.back() == '\'') {
            value = value.substr(1, value.size() - 2);
        }

        conditions.emplace_back(field, value);
    }
    return !conditions.empty();
}

static bool parseQuery(const std::string& query,
                       std::vector<std::string>& selectedFields,
                       std::string& fileName,
                       std::vector<std::pair<std::string, std::string>>& conditions) {
    std::string upperQuery = toUpper(query);
    size_t posSelect = upperQuery.find("SELECT ");
    size_t posFrom = upperQuery.find(" FROM ");
    if (posSelect == std::string::npos || posFrom == std::string::npos || posFrom < posSelect) {
        return false;
    }

    size_t posWhere = upperQuery.find(" WHERE ", posFrom + 6);
    std::string selectPart = query.substr(posSelect + 7, posFrom - (posSelect + 7));
    std::string fromPart;
    std::string wherePart;

    if (posWhere == std::string::npos) {
        fromPart = query.substr(posFrom + 6);
    } else {
        fromPart = query.substr(posFrom + 6, posWhere - (posFrom + 6));
        wherePart = query.substr(posWhere + 7);
    }

    if (!parseSelectClause(selectPart, selectedFields)) {
        return false;
    }
    if (!parseFromClause(fromPart, fileName)) {
        return false;
    }
    if (!wherePart.empty()) {
        if (!parseWhereConditions(wherePart, conditions)) {
            return false;
        }
    }
    return true;
}

static bool loadCsv(const std::string& path,
                    std::vector<std::string>& headers,
                    std::vector<std::vector<std::string>>& rows) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }

    std::string line;
    if (!std::getline(file, line)) {
        return false;
    }
    headers = splitCsvLine(line);

    while (std::getline(file, line)) {
        rows.push_back(splitCsvLine(line));
    }
    return true;
}

static bool rowMatchesConditions(const std::vector<std::string>& headers,
                                 const std::vector<std::string>& row,
                                 const std::vector<std::pair<std::string, std::string>>& conditions) {
    for (const auto& condition : conditions) {
        const std::string& field = condition.first;
        const std::string& expected = condition.second;
        bool conditionMatched = false;

        for (size_t i = 0; i < headers.size(); ++i) {
            if (headers[i] == field) {
                std::string cell = i < row.size() ? row[i] : std::string();
                if (cell == expected) {
                    conditionMatched = true;
                }
                break;
            }
        }

        if (conditionMatched) {
            return true;
        }
    }
    return conditions.empty();
}

static void printRow(const std::vector<std::string>& fields) {
    for (size_t i = 0; i < fields.size(); ++i) {
        std::cout << fields[i];
        if (i + 1 < fields.size()) {
            std::cout << "\t";
        }
    }
    std::cout << '\n';
}

int main() {
    std::cout << "CSV SQL Query Console Tool\n";
    std::cout << "Supported syntax: SELECT columns FROM file.csv [WHERE field = 'value' OR ...]" << std::endl;
    std::cout << "Type 'exit' to quit." << std::endl;

    bool interactive = isInteractiveTerminal();
    std::string line;
    while (true) {
        if (interactive) {
            std::cout << "sql> ";
            std::cout.flush();
        }
        if (!std::getline(std::cin, line)) {
            break;
        }

        line = trim(line);
        if (line.empty()) {
            continue;
        }
        if (toUpper(line) == "EXIT") {
            break;
        }

        std::vector<std::string> selectedFields;
        std::string fileName;
        std::vector<std::pair<std::string, std::string>> conditions;

        if (!parseQuery(line, selectedFields, fileName, conditions)) {
            std::cout << "Error: Invalid query syntax." << std::endl;
            continue;
        }

        std::vector<std::string> headers;
        std::vector<std::vector<std::string>> rows;
        if (!loadCsv(fileName, headers, rows)) {
            std::cout << "Error: Could not open or read file '" << fileName << "'" << std::endl;
            continue;
        }

        std::vector<size_t> selectedIndexes;
        bool selectAll = selectedFields.empty();
        if (!selectAll) {
            for (const std::string& field : selectedFields) {
                bool found = false;
                for (size_t i = 0; i < headers.size(); ++i) {
                    if (headers[i] == field) {
                        selectedIndexes.push_back(i);
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    std::cout << "Error: Unknown column '" << field << "'" << std::endl;
                    selectedIndexes.clear();
                    break;
                }
            }
            if (selectedIndexes.empty() && !selectedFields.empty()) {
                continue;
            }
        } else {
            selectedIndexes.resize(headers.size());
            for (size_t i = 0; i < headers.size(); ++i) {
                selectedIndexes[i] = i;
            }
        }

        std::vector<std::string> headerOutput;
        for (size_t index : selectedIndexes) {
            headerOutput.push_back(index < headers.size() ? headers[index] : std::string());
        }
        printRow(headerOutput);

        for (const auto& row : rows) {
            if (rowMatchesConditions(headers, row, conditions)) {
                std::vector<std::string> rowOutput;
                for (size_t index : selectedIndexes) {
                    rowOutput.push_back(index < row.size() ? row[index] : std::string());
                }
                printRow(rowOutput);
            }
        }
    }

    return 0;
}
