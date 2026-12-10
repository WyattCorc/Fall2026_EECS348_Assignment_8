/*
Program Name: EECS 348 Assignment 8
Description: Reads from the .CSV files listed below, uses a facade to run SQL commands to a MYSQL server using MYSQL driver and mySQL connection.
Inputs: student.csv, offering.csv, faculty.csv,course.csv and enrollment.csv all in the same working directory as the program
Outputs: Updated SQL tables on the Cycle server, using the mysqldriver include.
Collaborators: None
Other Sources: ChatGPT (base code and revisions), Base code (Assignment7.cpp). Claude(base revisions)
Original Author: Madelyn Armitage
Revised by: Wyatt Corcoran
Creation Date: 12/10/2026
Compile using:g++ Assignment8.cpp -o Assignment8 -lmysqlcppconn
*/
#include <iostream> // Provides console input and output.
#include <iomanip> // Provides column alignment and padding.
#include <string> // Stores credentials, SQL and result values.
#include <vector> // Stores headers, widths and one result row.
#include <memory> // Manages database resources automatically.
#include <algorithm> // Provides max for determining column widths.
#include <stdexcept> // Provides runtime_error for failed validation.
#include <fstream> // Provides CSV file input.
#include <cctype> // Provides character indetification for CSV checks.
#include <mysql_driver.h> // Provides the MySQL driver instance.
#include <cstdio> // Provides sscanf for reading date parts.
#include <mysql_connection.h> // Provides the connection interface.
#include <cppconn/statement.h> // Provides SQL statement execution.
#include <cppconn/resultset.h> // Provides access to returned rows.
#include <cppconn/resultset_metadata.h> // Provides column labels and display widths.
#include <cppconn/exception.h> // Provides MySQL exception details.
using namespace std; // Allows standard library names without a prefix.

class MySQLFacade { // Hides connection and statement handling behind one method.
private: // Keeps database handles internal.
    unique_ptr<sql::Connection> connection; // Releases the connection automatically.
    unique_ptr<sql::Statement> statement; // Releases the statement before the connection.
public: // Exposes the constructor and the single method.
    MySQLFacade(const string& username, const string& password) { // Connects to the MySQL server.
        sql::mysql::MySQL_Driver* driver = sql::mysql::get_mysql_driver_instance(); // Obtains the shared driver.
        connection.reset(driver->connect("mysql.eecs.ku.edu", username, password)); // Connects to the course server.
        connection->setSchema(username); // Selects the database matching the username.
        statement.reset(connection->createStatement()); // Creates a reusable SQL statement.
        statement->setResultSetType(sql::ResultSet::TYPE_FORWARD_ONLY); // Streams rows instead of buffering the whole result.
    } // Ends connection setup.
    unique_ptr<sql::ResultSet> sqlCommand(string command) { // Executes any SQL command.
        if (statement->execute(command)) { // True when the command returns rows.
            return unique_ptr<sql::ResultSet>(statement->getResultSet()); // Transfers the rows to the caller.
        } // Ends result check.
        return nullptr; // Commands such as CREATE and INSERT return no rows.
    } // Ends command execution.
}; // Ends MySQLFacade.
// Source: ChatGPT; separate formatting class inspired by Claude.
class ResultPrinter { // Formats results without storing all rows in an application vector.
private: // Keeps formatting helpers internal.
    void printBorder(const vector<size_t>& widths) const { // Draws a horizontal table boundary.
        cout << '+'; // Starts the boundary.
        for (size_t width : widths) { // Visits every column width.
            cout << string(width + 2, '-') << '+'; // Adds dashes and a column separator.
        } // Ends the column loop.
        cout << '\n'; // Moves to the next output line.
    } // Ends border printing.
    void printRow(const vector<string>& row, const vector<size_t>& widths) const { // Prints a single aligned row.
        cout << '|'; // Starts the row boundary.
        for (size_t i = 0; i < row.size(); ++i) { // Visits each cell.
            cout << ' ' << left << setw(static_cast<int>(widths[i])) << row[i] << " |"; // Pads the cell and closes its column.
        } // Ends the cell loop.
        cout << '\n'; // Finishes the row.
    } // Ends row printing.
public: // Exposes the result display method.
    void print(sql::ResultSet& results) const { // Reads and prints one row at a time.
        sql::ResultSetMetaData* metadata = results.getMetaData(); // Obtains result column information.
        size_t columnCount = metadata->getColumnCount(); // Determines the number of columns.
        vector<string> headers; // Holds the column labels.
        vector<size_t> widths; // Holds the corresponding display widths.
        vector<string> row; // Reuses storage for one row only.
        headers.reserve(columnCount); // Allocates space for all labels in advance.
        widths.reserve(columnCount); // Allocates space for all widths in advance.
        row.reserve(columnCount); // Allocates space for one complete row in advance.
        for (size_t i = 1; i <= columnCount; ++i) { // Connector column indexes begin at one.
            string label = metadata->getColumnLabel(i).asStdString(); // Reads the column label.
            headers.push_back(label); // Adds the label to the header vector.
            widths.push_back(max(max(label.size(), size_t(4)), size_t(metadata->getColumnDisplaySize(i)))); // Fits the label, NULL and declared display size.
        } // Ends header preparation.
        printBorder(widths); // Prints the top boundary.
        printRow(headers, widths); // Prints the column labels.
        printBorder(widths); // Separates labels from data.
        size_t count = 0; // Tracks the number of displayed rows.
        while (results.next()) { // Advances through the returned records.
            row.clear(); // Removes previous values while retaining vector capacity.
            for (size_t i = 1; i <= columnCount; ++i) { // Reads every column in the current record.
                row.push_back(results.isNull(i) ? "NULL" : results.getString(i).asStdString()); // Converts SQL NULL or the actual value to text.
            } // Ends value retrieval.
            printRow(row, widths); // Displays the record immediately.
            ++count; // Counts the displayed record.
        } // Ends result iteration.
        printBorder(widths); // Closes the table.
        cout << count << " row(s)\n\n"; // Reports how many records were displayed.
    } // Ends result printing.
}; // Ends ResultPrinter.

// Source: ChatGPT; modular organization inspired by Claude; SQL from instructor ZIP.
// Source: Claude; table definitions from the assignment instructions.
class TableManager { // Creates the tables and loads them from CSV files.
private: // Keeps CSV helpers internal.
    MySQLFacade& db; // Uses the existing Facade without copying it.

    vector<string> parseLine(const string& line) const { // Splits one CSV line into fields.
        vector<string> fields; // Holds the completed fields.
        string field; // Builds the current field.
        char quote = '\0'; // Records the open quote character, if any.
        for (size_t i = 0; i <= line.size(); ++i) { // Visits each character and the end of the line.
            char c = i < line.size() ? line[i] : '\0'; // Uses a null marker at the end.
            if (quote != '\0' && c != '\0') { // Handles text inside quotes.
                if (c != quote) field += c; // Keeps ordinary quoted text, including commas.
                else if (i + 1 < line.size() && line[i + 1] == quote) { field += c; ++i; } // Reads a doubled quote as one.
                else quote = '\0'; // Closes the quoted text.
            } else if ((c == '\'' || c == '"') && field.find_first_not_of(" \t") == string::npos) { // Detects an opening quote.
                quote = c; // Remembers which quote must close the field.
                field.clear(); // Discards spaces before the quote.
            } else if (c == ',' || c == '\0') { // Detects the end of a field.
                size_t first = field.find_first_not_of(" \t\r"); // Finds the first meaningful character.
                size_t last = field.find_last_not_of(" \t\r"); // Finds the last meaningful character.
                fields.push_back(first == string::npos ? "" : field.substr(first, last - first + 1)); // Stores the trimmed field.
                field.clear(); // Prepares for the next field.
            } else { // Handles ordinary unquoted text.
                field += c; // Adds the character to the field.
            } // Ends character handling.
        } // Ends the character loop.
        return fields; // Returns all fields.
    } // Ends line parsing.
    
     static string fixDate(const string& value) { // Converts M/D/YYYY dates to YYYY-MM-DD.
        int month, day, year; // Holds the date parts.
        char extra; // Detects unexpected trailing text.
        if (sscanf(value.c_str(), "%d/%d/%d%c", &month, &day, &year, &extra) != 3) return value; // Leaves other values unchanged.
        return to_string(year) + (month < 10 ? "-0" : "-") + to_string(month) + (day < 10 ? "-0" : "-") + to_string(day); // Builds the MySQL date.
    } // Ends date conversion.
    void loadTable(const string& table, const string& filename, string columns) { // Inserts every CSV row.
        ifstream file(filename); // Opens the CSV file.
        if (!file) throw runtime_error("Cannot open " + filename); // Reports a missing file.
        string line; // Holds one line of the file.
        bool firstRow = true; // Tracks header detection.
        size_t count = 0; // Counts inserted rows.
        while (getline(file, line)) { // Reads one line at a time.
            if (firstRow && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3); // Removes a byte-order mark.
            if (line.find_first_not_of(" \t\r,") == string::npos) continue; // Skips blank rows.
            vector<string> fields = parseLine(line); // Separates the values.
            if (firstRow) { // Examines the first row.
                firstRow = false; // Performs this check only once.
                if (fields[0].find_first_of("0123456789") == string::npos) { // A key without digits is a header.
                    columns = fields[0]; // Starts the column list from the header.
                    for (size_t i = 1; i < fields.size(); ++i) columns += ", " + fields[i]; // Adds remaining header names.
                    continue; // Does not insert the header as data.
                } // Ends header handling.
                if (table == "Student" && fields.size() > 5 && !isdigit(static_cast<unsigned char>(fields[5][0]))) { // Checks for ZIP-last order.
                    columns = "StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip"; // Uses the Assignment 7 insert order.
                } // Ends student column order check.
            } // Ends first-row handling.
            string values; // Builds the SQL value list.
            for (const string& field : fields) { // Converts each field to SQL.
                if (!values.empty()) values += ", "; // Separates values.
                if (field.empty() || field == "NULL" || field == "null") { // Detects a missing value.
                    values += "NULL"; // Writes SQL NULL without quotes.
                    continue; // Moves to the next field.
                } // Ends NULL handling.
                values += '\''; // Opens the SQL string.
                for (char c : fixDate(field)) { // Visits each character, converting slash dates first.
                    if (c == '\'' || c == '\\') values += c; // Doubles characters that need escaping.
                    values += c; // Adds the character.
                } // Ends escaping.
                values += '\''; // Closes the SQL string.
            } // Ends value conversion.
            db.sqlCommand("INSERT INTO " + table + " (" + columns + ") VALUES (" + values + ")"); // Inserts the row.
            ++count; // Counts the inserted row.
        } // Ends file reading.
        if (count == 0) throw runtime_error("No data rows in " + filename); // Rejects an empty file.
    } // Ends CSV loading.

public: // Exposes table setup to the application.
    explicit TableManager(MySQLFacade& facade) : db(facade) {} // Shares the Facade.
    void createTables() { // Recreates and populates the five tables.
        db.sqlCommand("DROP TABLE IF EXISTS Course, Enrollment, Faculty, Offering, Student"); // Allows repeated runs.

        db.sqlCommand("CREATE TABLE Course (CourseNo CHAR(6), CrsDesc VARCHAR(50), CrsUnits INTEGER, PRIMARY KEY (CourseNo))"); // Creates Course.
        loadTable("Course", "course.csv", "CourseNo, CrsDesc, CrsUnits"); // Loads Course.

        db.sqlCommand("CREATE TABLE Enrollment (OfferNo INTEGER, StdNo CHAR(11), EnrGrade DECIMAL(3,2), PRIMARY KEY (OfferNo, StdNo))"); // Creates Enrollment.
        loadTable("Enrollment", "enrollment.csv", "OfferNo, StdNo, EnrGrade"); // Loads Enrollment.

        db.sqlCommand("CREATE TABLE Faculty (FacNo CHAR(11), FacFirstName VARCHAR(30), FacLastName VARCHAR(30), FacCity VARCHAR(30), FacState CHAR(2), FacDept CHAR(10), FacRank CHAR(4), FacSalary DECIMAL(10,2), FacSupervisor CHAR(11), FacHireDate DATE, FacZipCode CHAR(10), PRIMARY KEY (FacNo))"); // Creates Faculty.
        loadTable("Faculty", "faculty.csv", "FacNo, FacFirstName, FacLastName, FacCity, FacState, FacDept, FacRank, FacSalary, FacSupervisor, FacHireDate, FacZipCode"); // Loads Faculty.

        db.sqlCommand("CREATE TABLE Offering (OfferNo INTEGER, CourseNo CHAR(6), OffTerm CHAR(6), OffYear INTEGER, OffLocation VARCHAR(30), OffTime VARCHAR(10), FacNo CHAR(11), OffDays CHAR(6) DEFAULT 'MW', PRIMARY KEY (OfferNo))"); // Creates Offering.
        loadTable("Offering", "offering.csv", "OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, FacNo, OffDays"); // Loads Offering.

        db.sqlCommand("CREATE TABLE Student (StdNo CHAR(11), StdFirstName VARCHAR(50), StdLastName VARCHAR(50), StdCity VARCHAR(50), StdState CHAR(2), StdZip CHAR(10), StdMajor CHAR(6), StdClass CHAR(6), StdGPA DECIMAL(3,2) DEFAULT 0, PRIMARY KEY (StdNo))"); // Creates Student.
        loadTable("Student", "student.csv", "StdNo, StdFirstName, StdLastName, StdCity, StdState, StdZip, StdMajor, StdClass, StdGPA"); // Loads Student.
    } // Ends table setup.
}; // Ends TableManager.


// Source: ChatGPT original query logic, reorganized with Claude-inspired class separation.
// Source: ChatGPT query logic; revised by Claude to use the Facade.
class Assignment8 { // Coordinates database setup and query execution.
private: // Keeps application components internal.
    MySQLFacade db; // Owns the database session.
    TableManager tables; // Creates and loads tables through the Facade.
    ResultPrinter printer; // Formats query results.
    void query(int number, const string& description, const string& selectSQL, // Accepts the label and selection.
               const string& changeSQL = "") { // Optionally accepts a modification.
        cout << number << ". " << description << "\n"; // Displays the requirement.
        if (!changeSQL.empty()) { // Performs a modification when supplied.
            db.sqlCommand(changeSQL); // Executes the modification.
            auto affected = db.sqlCommand("SELECT ROW_COUNT()"); // Requests the affected-row count.
            if (!affected->next() || affected->getInt(1) != 1) { // Verifies exactly one row changed.
                throw runtime_error("Expected one affected row."); // Stops with a diagnostic.
            } // Ends validation.
        } // Ends modification.
        auto results = db.sqlCommand(selectSQL); // Retrieves the query results.
        printer.print(*results); // Displays the results.
    } // Ends the query helper.
public: // Exposes application setup and execution.
    Assignment8(const string& username, const string& password) : db(username, password), tables(db) {} // Initializes components.
    void createTables() { tables.createTables(); } // Delegates table setup.
    void runQueries() { // Runs the twelve queries in order.
        query(1, // Filters students by major.
            "Retrieve all student information for those whose major is 'IS' from the Student table.", // Description.
            "SELECT * FROM Student WHERE StdMajor = 'IS'"); // SQL.
        query(2, // Keeps students with more than two enrollments.
            "Retrieve the student numbers (StdNo) of students who have enrolled in more than two courses from the Enrollment table.", // Description.
            "SELECT StdNo FROM Enrollment GROUP BY StdNo HAVING COUNT(*) > 2"); // SQL.
        query(3, // Includes hires through 2010.
            "List the first and last names of all professors from the Faculty table who have been employed for more than 15 years as of 2025, including those hired in 2010 or earlier.", // Description.
            "SELECT FacFirstName, FacLastName FROM Faculty WHERE FacHireDate < '2011-01-01'"); // SQL.
        query(4, // Lists distinct summer 2020 courses.
            "Retrieve all course numbers from the Offering table that were offered in Summer 2020.", // Description.
            "SELECT DISTINCT CourseNo FROM Offering WHERE OffTerm = 'SUMMER' AND OffYear = 2020"); // SQL.
        query(5, // Matches short and extended ZIP codes.
            "List the first and last names of all professors from the Faculty table who live in Zip code 98114.", // Description.
            "SELECT FacFirstName, FacLastName FROM Faculty WHERE FacZipCode LIKE '98114%'"); // SQL.
        query(6, // Finds the GPA just below the maximum.
            "Retrieve the second-highest GPA from the Student table.", // Description.
            "SELECT MAX(StdGPA) AS SecondHighestGPA FROM Student " // SQL.
            "WHERE StdGPA < (SELECT MAX(StdGPA) FROM Student)"); // SQL.
        query(7, // Matches identification numbers.
            "Retrieve the first and last names of individuals who appear in both the Student and Faculty tables.", // Description.
            "SELECT s.StdFirstName, s.StdLastName FROM Student s " // SQL.
            "INNER JOIN Faculty f ON s.StdNo = f.FacNo"); // SQL.
        query(8, // Counts enrollments, including zero.
            "Retrieve the student number (StdNo), first and last names, and the number of selected courses from the Student and Enrollment tables.", // Description.
            "SELECT s.StdNo, s.StdFirstName, s.StdLastName, COUNT(e.StdNo) AS NumberOfCourses " // SQL.
            "FROM Student s LEFT JOIN Enrollment e ON s.StdNo = e.StdNo " // SQL.
            "GROUP BY s.StdNo, s.StdFirstName, s.StdLastName"); // SQL.
        query(9, // Selects the three highest salaries.
            "Retrieve the first and last names of professors, along with their salaries, for the top three highest-paid professors from the Faculty table.", // Description.
            "SELECT FacFirstName, FacLastName, FacSalary FROM Faculty " // SQL.
            "ORDER BY FacSalary DESC, FacNo ASC LIMIT 3"); // SQL.
        query(10, // Inserts Alice, then displays students.
            "Insert a junior CS student named ALICE SMITH from TOPEKA, KS, Zip 66610-1234, with student number 888-88-8888 and a GPA of 3.85 into the Student table. Then display the updated table using SELECT * FROM Student.", // Description.
            "SELECT * FROM Student", // Selection.
            "INSERT INTO Student (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdZip, StdMajor, StdClass, StdGPA) " // Insertion.
            "VALUES ('888-88-8888', 'ALICE', 'SMITH', 'TOPEKA', 'KS', '66610-1234', 'CS', 'JR', 3.85)"); // Values.
        query(11, // Finds students without enrollments.
            "Retrieve all student information from the Student table for students who do not have any enrollment records in the Enrollment table.", // Description.
            "SELECT s.* FROM Student s WHERE NOT EXISTS " // SQL.
            "(SELECT 1 FROM Enrollment e WHERE e.StdNo = s.StdNo)"); // SQL.
        query(12, // Updates Bob, then displays students.
            "Student BOB NORBERT has moved to Overland Park, Kansas (KS). Update the StdCity and StdZip fields in the Student table to reflect this change, and then display the updated table using SELECT * FROM Student.", // Description.
            "SELECT * FROM Student", // Selection.
            // No exact ZIP was specified; 66212 is assumed.
            "UPDATE Student SET StdCity = 'OVERLAND PARK', StdState = 'KS', StdZip = '66212' " // Update.
            "WHERE StdNo = '124-56-7890' AND StdFirstName = 'BOB' AND StdLastName = 'NORBERT'"); // Filter.
    } // Ends the query sequence.
}; // Ends Assignment8.

// Source: ChatGPT; detailed SQL diagnostics inspired by Claude.
int main() { // Starts the application.
    try { // Handles validation, connection and execution errors.
        string username, password; // Holds credentials entered at runtime.
        cout << "MySQL username: "; // Requests the assigned username.
        getline(cin, username); // Reads the username.
        cout << "MySQL password (input visible): "; // Requests the password without storing it in source.
        getline(cin, password); // Reads the password.
        if (username.empty() || password.empty()) { // Rejects missing credentials.
            throw runtime_error("Username and password must not be empty."); // Reports invalid input.
        } // Ends empty-input validation.
        Assignment8 assignment(username, password); // Connects and initializes the application object.
        assignment.createTables(); // Resets and populates the assignment tables.
        assignment.runQueries(); // Executes and displays all twelve queries.
        return 0; // Indicates successful completion.
    } catch (const sql::SQLException& error) { // Handles MySQL-specific exceptions.
        cerr << "MySQL error: " << error.what() // Reports the database error message.
             << "\nError code: " << error.getErrorCode() // Reports the numeric MySQL error code.
             << "\nSQLState: " << error.getSQLState() << '\n'; // Reports the standardized SQL error state.
    } catch (const exception& error) { // Handles other errors, including input validation.
        cerr << "Error: " << error.what() << '\n'; // Prints the diagnostic message.
    } // Ends error handling.
    return 1; // Indicates unsuccessful completion.
} // Ends main.
