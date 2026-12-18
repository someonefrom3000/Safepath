/*
 * main.c - SafePath: Public Transport & Safety System
 *
 * The only main() of the project. It loads the shared data once and then
 * sends each person to the module of their role.
 */
#include "shared.h"
#include "passenger.h"
#include "driver.h"
#include "police.h"
#include "admin.h"

int main(void)
{
    int choice;

#ifdef _WIN32
    /* Show plain symbols and AI answers correctly in the Windows console. */
    system("chcp 65001 > nul");
#endif

    ensureDataDirectory();
    loadAllData();

    do
    {
        printf("\n====================================\n");
        printf("       WELCOME TO SAFEPATH\n");
        printf("  PUBLIC TRANSPORT & SAFETY SYSTEM\n");
        printf("====================================\n");
        printf("\nSelect Your Role:\n\n");
        printf("1. Passenger\n");
        printf("2. Driver\n");
        printf("3. Police\n");
        printf("4. Admin\n");
        printf("5. Exit\n");
        choice = readInt("\nEnter your choice: ");

        if (choice == 1) passengerModule();
        else if (choice == 2) driverModule();
        else if (choice == 3) policeModule();
        else if (choice == 4) adminModule();
        else if (choice == 5) printf("\nThank you for using SafePath. Stay safe!\n");
        else if (choice == 0 && inputEnded) break;
        else printf("Invalid choice. Please select a number from 1 to 5.\n");
    }
    while (choice != 5 && !inputEnded);

    return 0;
}
