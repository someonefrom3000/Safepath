/*
 * police.c - SafePath Police module.
 * Police see the safety reports and emergency reports sent by passengers and
 * drivers, and update their status. The new status is saved immediately, so
 * passengers, drivers and admins see it too.
 */
#include "shared.h"
#include "reports.h"
#include "police.h"

static void registerPolice(void)
{
    int id = createAccount(ROLE_POLICE, "Police Officer Registration", 1,
                           "Not Available", "Not applicable");

    if (id != -1)
    {
        printf("\nPolice registration completed successfully.\n");
        printf("Your Police Officer ID: %d\n", id);
        printf("You can now log in using your username and password.\n");
    }
}

static void policeMenu(void)
{
    int choice;

    do
    {
        printf("\n====================================\n");
        printf("             POLICE MENU\n");
        printf("====================================\n");
        printf("1. View all safety reports\n");
        printf("2. Search report by Report ID\n");
        printf("3. Filter reports by status\n");
        printf("4. Investigate/update report status\n");
        printf("5. Emergency Reports Dashboard\n");
        printf("6. Search Emergency Report\n");
        printf("7. Update Emergency Status\n");
        printf("0. Logout\n");
        choice = readInt("Enter your choice: ");

        if (choice == 1) viewAllSafetyReports();
        else if (choice == 2) searchSafetyReport();
        else if (choice == 3) filterSafetyReportsByStatus();
        else if (choice == 4) updateSafetyReportStatus();
        else if (choice == 5) viewEmergencyDashboard();
        else if (choice == 6) searchEmergencyReport();
        else if (choice == 7) updateEmergencyReportStatus();
        else if (choice == 0) printf("You have logged out.\n");
        else printf("Invalid choice. Please select an option from the menu.\n");

        if (choice != 0) pressEnter();
    }
    while (choice != 0 && !inputEnded);
}

/* Police registration / login screen, called from the main menu. */
void policeModule(void)
{
    int choice;
    int policeId;

    do
    {
        printf("\n====================================\n");
        printf("          SAFEPATH - POLICE\n");
        printf("====================================\n");
        printf("1. Police officer registration\n");
        printf("2. Police officer login\n");
        printf("0. Back to main menu\n");
        choice = readInt("Enter your choice: ");

        if (choice == 1)
        {
            registerPolice();
        }
        else if (choice == 2)
        {
            policeId = loginAccount(ROLE_POLICE, "Police Officer Login", "Officer ");
            if (policeId != -1) policeMenu();
        }
        else if (choice != 0)
        {
            printf("Invalid choice. Please try again.\n");
        }

        if (choice != 0) pressEnter();
    }
    while (choice != 0 && !inputEnded);
}
