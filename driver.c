/*
 * driver.c - SafePath Driver module.
 * Profile and ratings, assigned bus (set by the admin), bus routes, trip
 * status, maintenance/road issue notes, safety reports and emergency reports.
 */
#include "shared.h"
#include "reports.h"
#include "driver.h"

static void registerDriver(void)
{
    int id = createAccount(ROLE_DRIVER, "Driver Registration", 0,
                           "Not on trip", "No maintenance note");

    if (id != -1)
    {
        printf("\nDriver registration successful!\n");
        printf("Your Driver ID is: %d\n", id);
        printf("Your bus must be assigned by the Administrator.\n");
    }
}

static void viewMyProfile(int driverId)
{
    int index = findUserById(driverId);
    float average = 0.0f;
    int busIndex;

    if (index == -1)
    {
        printf("Driver profile could not be found.\n");
        return;
    }

    if (users[index].ratingCount > 0) average = users[index].ratingTotal / users[index].ratingCount;

    printf("\n--- My Driver Profile ---\n");
    printf("Driver ID: %d\n", users[index].id);
    printf("Name: %s\n", users[index].name);
    printf("Username: %s\n", users[index].username);
    printf("Average rating: %.2f/10\n", average);
    printf("Number of ratings: %d\n", users[index].ratingCount);
    printf("Current trip status: %s\n", users[index].tripStatus);
    printf("Latest maintenance note: %s\n", users[index].maintenanceNote);

    busIndex = findBusForDriver(driverId);
    if (busIndex != -1)
        printf("Assigned bus: %s (Bus ID: %d)\n", buses[busIndex].busName, buses[busIndex].id);
    else
        printf("Assigned bus: Not assigned yet\n");
}

static void viewAssignedBus(int driverId)
{
    int busIndex = findBusForDriver(driverId);

    printf("\n--- My Assigned Bus ---\n");
    if (busIndex == -1)
    {
        printf("No bus has been assigned to your account yet.\n");
        return;
    }

    printf("Bus ID: %d\n", buses[busIndex].id);
    printf("Bus name: %s\n", buses[busIndex].busName);
    printf("Bus type: %s\n", buses[busIndex].busType);
    printf("Total seats: %d\n", buses[busIndex].totalSeats);
    printf("Available seats: %d\n", buses[busIndex].availableSeats);
    printf("Female-reserved seats: %d\n", buses[busIndex].femaleSeats);
    printf("Available female-reserved seats: %d\n", buses[busIndex].availableFemaleSeats);
}

static void viewMyRoutes(int driverId)
{
    int busIndex = findBusForDriver(driverId);
    int i;
    int found = 0;

    printf("\n--- My Bus Routes ---\n");
    if (busIndex == -1)
    {
        printf("You do not have an assigned bus yet.\n");
        return;
    }

    for (i = 0; i < routeCount; i++)
    {
        if (routes[i].busId == buses[busIndex].id && routes[i].active == 1)
        {
            printf("Route ID: %d | %s to %s | Distance: %.1f km | Duration: %.1f minutes | Fare: %.2f taka\n",
                   routes[i].id, routes[i].start, routes[i].destination, routes[i].distance,
                   routes[i].duration, routes[i].fare);
            found = 1;
        }
    }

    if (!found) printf("No active routes are assigned to your bus.\n");
}

static void updateTripStatus(int driverId)
{
    static const char *statuses[6] =
    {
        "Not on trip", "Waiting for passengers", "Trip started", "On the way", "Trip completed", "Delayed"
    };
    int index = findUserById(driverId);
    int choice, i;

    if (index == -1)
    {
        printf("Driver account not found.\n");
        return;
    }

    printf("\n--- Update Trip Status ---\n");
    printf("Current status: %s\n", users[index].tripStatus);
    for (i = 0; i < 6; i++) printf("%d. %s\n", i + 1, statuses[i]);
    choice = readInt("Choose the new status: ");

    if (choice < 1 || choice > 6)
    {
        printf("Invalid status choice.\n");
        return;
    }

    copyText(users[index].tripStatus, statuses[choice - 1], 30);
    saveUsers();
    printf("Your trip status has been updated to: %s\n", users[index].tripStatus);
}

/* Bus and road condition feedback; the admin sees it in the driver record. */
static void submitMaintenanceNote(int driverId)
{
    int index = findUserById(driverId);
    char note[TEXT_LEN];

    if (index == -1)
    {
        printf("Driver account not found.\n");
        return;
    }

    printf("\n--- Report Maintenance Issue ---\n");
    printf("Describe the vehicle or road issue: ");
    readLine(note, TEXT_LEN);

    if (note[0] == '\0')
    {
        printf("The maintenance note cannot be empty.\n");
        return;
    }

    copyText(users[index].maintenanceNote, note, TEXT_LEN);
    saveUsers();
    printf("Your maintenance issue has been saved.\n");
    printf("Note: The Administrator can view this note in the shared driver record.\n");
}

static void submitSafetyReport(int driverId)
{
    int id;

    printf("\n--- Submit Safety Report ---\n");
    id = createSafetyReport(driverId);
    if (id != -1)
    {
        printf("\nYour safety report has been submitted successfully.\n");
        printf("Report ID: %d\n", id);
        printf("Current status: Pending\n");
    }
}

static void submitEmergencyReport(int driverId)
{
    int id;

    printf("\n--- Report an Emergency ---\n");
    id = createEmergencyReport(driverId);
    if (id != -1)
    {
        printf("\nYour emergency report has been sent to the police.\n");
        printf("Your Emergency ID is: %d\n", id);
    }
}

static void showMyReports(int driverId)
{
    viewMySafetyReports(driverId);
    viewMyEmergencyReports(driverId);
}

static void driverMenu(int driverId)
{
    int choice;

    do
    {
        printf("\n====================================\n");
        printf("             DRIVER MENU\n");
        printf("====================================\n");
        printf("1. View my profile and ratings\n");
        printf("2. View my assigned bus\n");
        printf("3. View my bus routes\n");
        printf("4. Update trip status\n");
        printf("5. Report vehicle/road maintenance issue\n");
        printf("6. Submit a safety report\n");
        printf("7. Report an emergency\n");
        printf("8. View my reports and their status\n");
        printf("0. Logout\n");
        choice = readInt("Enter your choice: ");

        if (choice == 1) viewMyProfile(driverId);
        else if (choice == 2) viewAssignedBus(driverId);
        else if (choice == 3) viewMyRoutes(driverId);
        else if (choice == 4) updateTripStatus(driverId);
        else if (choice == 5) submitMaintenanceNote(driverId);
        else if (choice == 6) submitSafetyReport(driverId);
        else if (choice == 7) submitEmergencyReport(driverId);
        else if (choice == 8) showMyReports(driverId);
        else if (choice == 0) printf("You have logged out.\n");
        else printf("Invalid choice. Please select an option from the menu.\n");

        if (choice != 0) pressEnter();
    }
    while (choice != 0 && !inputEnded);
}

/* Driver registration / login screen, called from the main menu. */
void driverModule(void)
{
    int choice;
    int driverId;

    do
    {
        printf("\n====================================\n");
        printf("         SAFEPATH - DRIVER\n");
        printf("====================================\n");
        printf("1. Register as a driver\n");
        printf("2. Driver login\n");
        printf("0. Back to main menu\n");
        choice = readInt("Enter your choice: ");

        if (choice == 1)
        {
            registerDriver();
        }
        else if (choice == 2)
        {
            driverId = loginAccount(ROLE_DRIVER, "Driver Login", "");
            if (driverId != -1) driverMenu(driverId);
        }
        else if (choice != 0)
        {
            printf("Invalid choice. Please try again.\n");
        }

        if (choice != 0) pressEnter();
    }
    while (choice != 0 && !inputEnded);
}
