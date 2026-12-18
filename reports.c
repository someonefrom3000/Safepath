/*
 * reports.c - safety reports and emergency reports.
 * The same functions serve passengers, drivers, police and admins, so all of
 * them always see the same report data and the same status.
 */
#include "reports.h"

#define REPORT_STATUS_COUNT 5
#define EMERGENCY_STATUS_COUNT 4

static const char *reportStatuses[REPORT_STATUS_COUNT] =
{
    "Pending", "Under Investigation", "Violation Confirmed", "Issue Solved", "Closed"
};

static const char *emergencyStatuses[EMERGENCY_STATUS_COUNT] =
{
    "Pending", "Accepted", "Responding", "Resolved"
};

/* ====================== safety reports ====================== */

/* Ask the reporter for the details and store a new safety report. */
int createSafetyReport(int reporterId)
{
    Report newReport;

    if (reportCount >= MAX_REPORTS)
    {
        printf("Report storage is full. Please try again later.\n");
        return -1;
    }

    memset(&newReport, 0, sizeof(newReport));
    newReport.id = nextReportId();
    newReport.reporterId = reporterId;

    printf("Who or what is this report about? ");
    readLine(newReport.against, NAME_LEN);
    printf("Describe the safety issue: ");
    readLine(newReport.description, TEXT_LEN);

    if (newReport.against[0] == '\0' || newReport.description[0] == '\0')
    {
        printf("The report subject and description cannot be empty.\n");
        return -1;
    }

    copyText(newReport.status, "Pending", 40);
    currentTimeText(newReport.reportTime, 40);

    reports[reportCount] = newReport;
    reportCount++;
    if (!saveReports())
    {
        reportCount--;
        return -1;
    }
    return newReport.id;
}

/* Print one report with the reporter's details. */
void printReport(int reportIndex)
{
    int reporterIndex;

    if (reportIndex < 0 || reportIndex >= reportCount)
    {
        printf("Report not found.\n");
        return;
    }

    reporterIndex = findUserById(reports[reportIndex].reporterId);

    printf("\n--------------------------------------------\n");
    printf("Report ID: %d\n", reports[reportIndex].id);
    printf("Reported person/subject: %s\n", reports[reportIndex].against);
    printf("Description: %s\n", reports[reportIndex].description);
    printf("Submitted at: %s\n", reports[reportIndex].reportTime);
    printf("Current status: %s\n", reports[reportIndex].status);

    if (reporterIndex != -1)
    {
        printf("Submitted by: %s\n", users[reporterIndex].name);
        printf("Reporter role: %s\n", users[reporterIndex].role);
        printf("Reporter ID: %d\n", users[reporterIndex].id);
    }
    else
    {
        printf("Reporter ID: %d (account not found)\n", reports[reportIndex].reporterId);
    }
    printf("--------------------------------------------\n");
}

void viewAllSafetyReports(void)
{
    int i;

    printf("\n========== ALL SAFETY REPORTS ==========\n");
    if (reportCount == 0)
    {
        printf("There are no safety reports at the moment.\n");
        return;
    }
    for (i = 0; i < reportCount; i++) printReport(i);
}

/* Show only the reports that were submitted by users of one role. */
void viewSafetyReportsFromRole(const char role[])
{
    int i, reporterIndex, found = 0;

    printf("\n========== SAFETY REPORTS FROM %s ACCOUNTS ==========\n", role);
    for (i = 0; i < reportCount; i++)
    {
        reporterIndex = findUserById(reports[i].reporterId);
        if (reporterIndex != -1 && strcmp(users[reporterIndex].role, role) == 0)
        {
            printReport(i);
            found = 1;
        }
    }
    if (!found) printf("No safety reports from %s accounts were found.\n", role);
}

/* A passenger or driver follows the status of their own reports. */
void viewMySafetyReports(int userId)
{
    int i, found = 0;

    printf("\n--- My Safety Reports ---\n");
    for (i = 0; i < reportCount; i++)
    {
        if (reports[i].reporterId == userId)
        {
            printf("\nReport ID: %d\nAbout: %s\nDescription: %s\nSubmitted at: %s\nStatus: %s\n",
                   reports[i].id, reports[i].against, reports[i].description,
                   reports[i].reportTime, reports[i].status);
            found = 1;
        }
    }
    if (!found) printf("You have not submitted any safety reports.\n");
}

void searchSafetyReport(void)
{
    int reportId = readInt("\nEnter the Report ID: ");
    int reportIndex = findReportById(reportId);

    if (reportIndex == -1)
    {
        printf("No report was found with that ID.\n");
        return;
    }
    printReport(reportIndex);
}

static void printReportStatusMenu(void)
{
    int i;
    for (i = 0; i < REPORT_STATUS_COUNT; i++) printf("%d. %s\n", i + 1, reportStatuses[i]);
}

void filterSafetyReportsByStatus(void)
{
    int choice, i, found = 0;

    printf("\n--- Filter Reports by Status ---\n");
    printReportStatusMenu();
    choice = readInt("Choose a status: ");

    if (choice < 1 || choice > REPORT_STATUS_COUNT)
    {
        printf("Invalid status choice.\n");
        return;
    }

    printf("\nReports with status: %s\n", reportStatuses[choice - 1]);
    for (i = 0; i < reportCount; i++)
    {
        if (strcmp(reports[i].status, reportStatuses[choice - 1]) == 0)
        {
            printReport(i);
            found = 1;
        }
    }
    if (!found) printf("No reports have this status.\n");
}

/* Police and admin change the investigation status of a report. */
void updateSafetyReportStatus(void)
{
    int reportId, reportIndex, choice;

    if (reportCount == 0)
    {
        printf("There are no reports to investigate.\n");
        return;
    }

    viewAllSafetyReports();
    reportId = readInt("\nEnter the Report ID to update: ");
    reportIndex = findReportById(reportId);

    if (reportIndex == -1)
    {
        printf("Invalid Report ID.\n");
        return;
    }

    printf("\nSelected report details:\n");
    printReport(reportIndex);

    printf("\n--- Update Investigation Status ---\n");
    printReportStatusMenu();
    choice = readInt("Choose the new status: ");

    if (choice < 1 || choice > REPORT_STATUS_COUNT)
    {
        printf("Invalid status choice. No changes were made.\n");
        return;
    }

    if (choice == 3 &&
        !readYesNo("Confirm that the reported violation has been verified? (Y/N): "))
    {
        printf("Violation confirmation cancelled. Status was not changed.\n");
        return;
    }

    copyText(reports[reportIndex].status, reportStatuses[choice - 1], 40);
    if (saveReports())
    {
        printf("\nReport status updated successfully.\n");
        printf("New status: %s\n", reports[reportIndex].status);
    }
}

/* ====================== emergency reports ====================== */

/* Passenger or driver sends an emergency report that police and admin can see. */
int createEmergencyReport(int reporterId)
{
    EmergencyReport newReport;
    int userIndex = findUserById(reporterId);
    int typeChoice;
    static const char *types[5] =
    {
        "Accident", "Harassment or threat", "Medical emergency", "Fire", "Theft or crime"
    };

    if (userIndex == -1)
    {
        printf("Your account could not be found.\n");
        return -1;
    }
    if (emergencyReportCount >= MAX_EMERGENCY_REPORTS)
    {
        printf("Emergency report storage is full.\n");
        return -1;
    }

    memset(&newReport, 0, sizeof(newReport));
    newReport.id = nextEmergencyId();
    newReport.reporterId = reporterId;
    copyText(newReport.reporterName, users[userIndex].name, NAME_LEN);
    copyText(newReport.reporterRole, users[userIndex].role, 20);

    printf("\nIf you are in immediate danger, call the national emergency number 999 first.\n");
    printf("\nEmergency type:\n");
    printf("1. Accident\n2. Harassment or threat\n3. Medical emergency\n4. Fire\n");
    printf("5. Theft or crime\n6. Other (type your own)\n");
    typeChoice = readInt("Choose the emergency type: ");

    if (typeChoice >= 1 && typeChoice <= 5)
    {
        copyText(newReport.emergencyType, types[typeChoice - 1], 50);
    }
    else if (typeChoice == 6)
    {
        printf("Describe the type of emergency: ");
        readLine(newReport.emergencyType, 50);
    }
    else
    {
        printf("Invalid emergency type. Report cancelled.\n");
        return -1;
    }

    printf("Describe what happened: ");
    readLine(newReport.description, TEXT_LEN);
    printf("Where is the emergency (location)? ");
    readLine(newReport.location, LOCATION_LEN);
    printf("Contact phone number: ");
    readLine(newReport.contact, CONTACT_LEN);

    if (newReport.emergencyType[0] == '\0' || newReport.description[0] == '\0' ||
        newReport.location[0] == '\0')
    {
        printf("Type, description and location are required. Report cancelled.\n");
        return -1;
    }
    if (newReport.contact[0] == '\0') copyText(newReport.contact, "Not provided", CONTACT_LEN);

    copyText(newReport.status, "Pending", 30);
    currentTimeText(newReport.reportTime, 40);

    emergencyReports[emergencyReportCount] = newReport;
    emergencyReportCount++;
    if (!saveEmergencyReports())
    {
        emergencyReportCount--;
        return -1;
    }
    return newReport.id;
}

void printEmergencyReport(int index)
{
    EmergencyReport *report;

    if (index < 0 || index >= emergencyReportCount) return;
    report = &emergencyReports[index];

    printf("\n--------------------------------------------\n");
    printf("Emergency ID: %d\n", report->id);
    printf("Emergency type: %s\n", report->emergencyType);
    printf("Reported by: %s (%s, ID: %d)\n", report->reporterName, report->reporterRole, report->reporterId);
    printf("Description: %s\n", report->description);
    printf("Location: %s\n", report->location);
    printf("Contact: %s\n", report->contact);
    printf("Submitted at: %s\n", report->reportTime);
    printf("Status: %s\n", report->status);
    printf("--------------------------------------------\n");
}

void viewEmergencyDashboard(void)
{
    int i;

    printf("\n========== EMERGENCY REPORTS DASHBOARD ==========\n");
    if (emergencyReportCount == 0)
    {
        printf("No emergency reports have been submitted.\n");
        return;
    }
    for (i = 0; i < emergencyReportCount; i++) printEmergencyReport(i);
}

/* A passenger or driver follows the status of their own emergency reports. */
void viewMyEmergencyReports(int userId)
{
    int i, found = 0;

    printf("\n--- My Emergency Reports ---\n");
    for (i = 0; i < emergencyReportCount; i++)
    {
        if (emergencyReports[i].reporterId == userId)
        {
            printf("\nEmergency ID: %d\nType: %s\nLocation: %s\nSubmitted at: %s\nStatus: %s\n",
                   emergencyReports[i].id, emergencyReports[i].emergencyType,
                   emergencyReports[i].location, emergencyReports[i].reportTime,
                   emergencyReports[i].status);
            found = 1;
        }
    }
    if (!found) printf("You have not submitted any emergency reports.\n");
}

void searchEmergencyReport(void)
{
    int i;
    int id = readInt("Enter Emergency ID: ");

    for (i = 0; i < emergencyReportCount; i++)
    {
        if (emergencyReports[i].id == id)
        {
            printEmergencyReport(i);
            return;
        }
    }
    printf("Emergency report not found.\n");
}

void updateEmergencyReportStatus(void)
{
    int i, id, found = -1, choice;

    if (emergencyReportCount == 0)
    {
        printf("There are no emergency reports to update.\n");
        return;
    }

    for (i = 0; i < emergencyReportCount; i++) printEmergencyReport(i);
    id = readInt("Enter Emergency ID to update: ");
    for (i = 0; i < emergencyReportCount; i++)
    {
        if (emergencyReports[i].id == id)
        {
            found = i;
            break;
        }
    }
    if (found == -1)
    {
        printf("Emergency report not found.\n");
        return;
    }

    printf("\n");
    for (i = 0; i < EMERGENCY_STATUS_COUNT; i++) printf("%d. %s\n", i + 1, emergencyStatuses[i]);
    choice = readInt("Select new status: ");
    if (choice < 1 || choice > EMERGENCY_STATUS_COUNT)
    {
        printf("Invalid status. No changes were made.\n");
        return;
    }

    copyText(emergencyReports[found].status, emergencyStatuses[choice - 1], 30);
    if (saveEmergencyReports())
        printf("Emergency status updated to %s.\n", emergencyReports[found].status);
}
