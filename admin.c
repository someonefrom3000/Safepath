/*
 * admin.c - SafePath Admin module.
 *
 * Admin dashboard:
 *   1. Manage Passenger   2. Manage Driver   3. Manage Police   4. Logout
 *
 * All data is the shared system data, so what the admin changes (buses,
 * routes, driver assignments, report status ...) is seen at once by the
 * passenger, driver and police modules.
 */
#include "shared.h"
#include "reports.h"
#include "admin.h"

/* ====================== accounts ====================== */

static void registerAdmin(void)
{
    int id = createAccount(ROLE_ADMIN, "SafePath Administrator Registration", 1,
                           "Administrator", "Not applicable");

    if (id != -1)
    {
        printf("\nAdministrator registration successful!\n");
        printf("Your Admin ID: %d\n", id);
    }
}

/* List all accounts of one role. */
static void showUsersByRole(const char role[])
{
    int i, found = 0;

    printf("\n========== %s ACCOUNTS ==========\n", role);
    for (i = 0; i < userCount; i++)
    {
        if (strcmp(users[i].role, role) == 0)
        {
            printf("ID: %d | Name: %s | Username: %s\n", users[i].id, users[i].name, users[i].username);
            found = 1;
        }
    }
    if (!found) printf("No %s accounts found.\n", role);
}

/* List every account of every role (system overview). */
static void showAllUsers(void)
{
    int i;

    printf("\n========== ALL REGISTERED ACCOUNTS ==========\n");
    if (userCount == 0)
    {
        printf("No registered users.\n");
        return;
    }
    for (i = 0; i < userCount; i++)
    {
        printf("ID: %d | Name: %s | Username: %s | Role: %s\n",
               users[i].id, users[i].name, users[i].username, users[i].role);
    }
}

/* Ask for a user id and return the index only if the account has the given role. */
static int chooseUserOfRole(const char role[], const char message[])
{
    int id = readInt(message);
    int index = findUserById(id);

    if (index < 0 || strcmp(users[index].role, role) != 0)
    {
        printf("No %s account was found with that ID.\n", role);
        return -1;
    }
    return index;
}

static void showUserDetails(const char role[])
{
    int i = chooseUserOfRole(role, "Enter account ID: ");
    int busIndex;

    if (i < 0) return;
    printf("\nID: %d\nName: %s\nUsername: %s\nRole: %s\n",
           users[i].id, users[i].name, users[i].username, users[i].role);

    if (strcmp(users[i].role, ROLE_DRIVER) == 0)
    {
        printf("Average rating: %.2f/10\nRatings: %d\nTrip status: %s\nMaintenance note: %s\n",
               users[i].ratingCount ? users[i].ratingTotal / users[i].ratingCount : 0.0f,
               users[i].ratingCount, users[i].tripStatus, users[i].maintenanceNote);
        busIndex = findBusForDriver(users[i].id);
        if (busIndex >= 0)
            printf("Assigned bus: %s (ID %d)\n", buses[busIndex].busName, buses[busIndex].id);
        else
            printf("Assigned bus: Not assigned\n");
    }
}

static void editUser(const char role[])
{
    int i = chooseUserOfRole(role, "Enter account ID to edit: ");
    char value[NAME_LEN];

    if (i < 0) return;
    printf("Current name: %s\nNew name (press Enter to keep): ", users[i].name);
    readLine(value, NAME_LEN);
    if (value[0]) copyText(users[i].name, value, NAME_LEN);

    printf("Current username: %s\nNew username (press Enter to keep): ", users[i].username);
    readLine(value, NAME_LEN);
    if (value[0])
    {
        if (findUserByUsername(value) != -1) printf("Username already exists; keeping old username.\n");
        else copyText(users[i].username, value, NAME_LEN);
    }
    saveUsers();
    printf("User information updated.\n");
}

static void deleteUser(const char role[])
{
    int i = chooseUserOfRole(role, "Enter account ID to delete: ");
    int id, j;

    if (i < 0) return;
    if (strcmp(users[i].role, ROLE_ADMIN) == 0)
    {
        printf("Administrator accounts cannot be deleted from this menu.\n");
        return;
    }
    id = users[i].id;

    if (!readYesNo("Delete this account permanently? (Y/N): "))
    {
        printf("Cancelled.\n");
        return;
    }

    /* A deleted driver leaves the bus unassigned; a deleted passenger loses subscriptions. */
    for (j = 0; j < busCount; j++) if (buses[j].driverId == id) buses[j].driverId = 0;
    saveBuses();
    for (j = 0; j < subscriptionCount; j++)
        if (subscriptions[j].passengerId == id) subscriptions[j].active = 0;
    saveSubscriptions();

    removePasswordRecord(id);

    for (j = i; j < userCount - 1; j++) users[j] = users[j + 1];
    userCount--;
    saveUsers();
    printf("User account deleted. Historical tickets and reports are retained.\n");
}

/* Account tools for one role (view, details, edit, delete). */
static void roleAccountMenu(const char role[])
{
    int c;

    do
    {
        printf("\n--- %s ACCOUNT MANAGEMENT ---\n", role);
        printf("1. View %s accounts\n", role);
        printf("2. View account details by ID\n");
        printf("3. Edit account name/username by ID\n");
        printf("4. Delete account by ID\n");
        printf("0. Back\n");
        c = readInt("Choice: ");
        if (c == 1) showUsersByRole(role);
        else if (c == 2) { showUsersByRole(role); showUserDetails(role); }
        else if (c == 3) { showUsersByRole(role); editUser(role); }
        else if (c == 4) { showUsersByRole(role); deleteUser(role); }
        else if (c != 0) printf("Invalid choice.\n");
        if (c != 0) pressEnter();
    } while (c != 0 && !inputEnded);
}

/* ====================== buses ====================== */

/* Store "pink", "Pink Bus" ... as "Pink" so the Pink Bus finder always works. */
static void normalizeBusType(char busType[])
{
    if (startsWithIgnoreCase(busType, "pink")) copyText(busType, "Pink", 20);
}

static void listBuses(void)
{
    int i, di;

    printf("\n========== BUS FLEET ==========\n");
    if (!busCount)
    {
        printf("No buses have been added.\n");
        return;
    }
    for (i = 0; i < busCount; i++)
    {
        di = findUserById(buses[i].driverId);
        printf("Bus ID: %d | %s | Type: %s | Seats: %d | Available: %d | Female seats: %d/%d | Driver: ",
               buses[i].id, buses[i].busName, buses[i].busType, buses[i].totalSeats,
               buses[i].availableSeats, buses[i].availableFemaleSeats, buses[i].femaleSeats);
        if (di >= 0) printf("%s (ID %d)\n", users[di].name, users[di].id);
        else printf("Not assigned\n");
    }
}

static void addBus(void)
{
    Bus b;

    if (busCount >= MAX_BUSES)
    {
        printf("Bus storage is full.\n");
        return;
    }
    memset(&b, 0, sizeof(b));
    b.id = nextBusId();
    printf("\n--- ADD NEW BUS ---\nBus name: ");
    readLine(b.busName, NAME_LEN);
    printf("Bus type (AC / Non-AC / Pink): ");
    readLine(b.busType, 20);
    normalizeBusType(b.busType);
    b.totalSeats = readInt("Total seats: ");
    b.femaleSeats = readInt("Female-reserved seats: ");
    if (!b.busName[0] || !b.busType[0] || b.totalSeats <= 0 ||
        b.femaleSeats < 0 || b.femaleSeats > b.totalSeats)
    {
        printf("Invalid bus information. Bus was not added.\n");
        return;
    }
    b.availableSeats = b.totalSeats;
    b.availableFemaleSeats = b.femaleSeats;
    b.driverId = 0;
    buses[busCount++] = b;
    saveBuses();
    printf("Bus added successfully. Bus ID: %d\n", b.id);
}

/* Show the driver accounts and let the admin pick one. Returns the id or -1. */
static int chooseDriver(void)
{
    int i, found = 0, id;

    printf("\nAvailable driver accounts:\n");
    for (i = 0; i < userCount; i++)
    {
        if (strcmp(users[i].role, ROLE_DRIVER) == 0)
        {
            printf("ID: %d | %s | Status: %s\n", users[i].id, users[i].name, users[i].tripStatus);
            found = 1;
        }
    }
    if (!found)
    {
        printf("No driver accounts found.\n");
        return -1;
    }
    id = readInt("Enter Driver ID: ");
    i = findUserById(id);
    if (i < 0 || strcmp(users[i].role, ROLE_DRIVER) != 0)
    {
        printf("Invalid driver ID.\n");
        return -1;
    }
    return id;
}

/* The driver module shows this assignment as soon as it is saved. */
static void assignBusDriver(void)
{
    int busId, bi, driverId, i;

    listBuses();
    busId = readInt("Enter Bus ID: ");
    bi = findBusById(busId);
    if (bi < 0)
    {
        printf("Bus not found.\n");
        return;
    }
    driverId = chooseDriver();
    if (driverId < 0) return;

    /* One driver drives one bus: remove the driver from any other bus. */
    for (i = 0; i < busCount; i++)
        if (i != bi && buses[i].driverId == driverId) buses[i].driverId = 0;
    buses[bi].driverId = driverId;
    saveBuses();
    printf("Driver assigned to bus successfully.\n");
}

static void editBus(void)
{
    int id, bi, total, female, booked, femaleBooked;
    char value[NAME_LEN];

    listBuses();
    id = readInt("Enter Bus ID to edit: ");
    bi = findBusById(id);
    if (bi < 0)
    {
        printf("Bus not found.\n");
        return;
    }
    printf("New bus name (Enter to keep %s): ", buses[bi].busName);
    readLine(value, NAME_LEN);
    if (value[0]) copyText(buses[bi].busName, value, NAME_LEN);

    printf("New bus type (Enter to keep %s; AC / Non-AC / Pink): ", buses[bi].busType);
    readLine(value, 20);
    if (value[0])
    {
        normalizeBusType(value);
        copyText(buses[bi].busType, value, 20);
    }

    total = readInt("New total seats (0 to keep current): ");
    female = readInt("New female-reserved seats (-1 to keep current): ");
    if (total <= 0) total = buses[bi].totalSeats;
    if (female < 0) female = buses[bi].femaleSeats;

    booked = buses[bi].totalSeats - buses[bi].availableSeats;
    femaleBooked = buses[bi].femaleSeats - buses[bi].availableFemaleSeats;

    if (female > total || total < booked || female < femaleBooked ||
        (booked - femaleBooked) > (total - female))
    {
        printf("Those seat counts are not possible with the seats already booked. Seat counts unchanged.\n");
    }
    else
    {
        buses[bi].totalSeats = total;
        buses[bi].availableSeats = total - booked;
        buses[bi].femaleSeats = female;
        buses[bi].availableFemaleSeats = female - femaleBooked;
    }
    saveBuses();
    printf("Bus details updated.\n");
}

static void removeBus(void)
{
    int id, bi, i;

    listBuses();
    id = readInt("Enter Bus ID to remove: ");
    bi = findBusById(id);
    if (bi < 0)
    {
        printf("Bus not found.\n");
        return;
    }
    for (i = 0; i < routeCount; i++) if (routes[i].busId == id) routes[i].active = 0;
    for (i = 0; i < subscriptionCount; i++) if (subscriptions[i].busId == id) subscriptions[i].active = 0;
    for (i = bi; i < busCount - 1; i++) buses[i] = buses[i + 1];
    busCount--;
    saveBuses();
    saveRoutes();
    saveSubscriptions();
    printf("Bus removed. Its routes were deactivated and subscriptions cancelled.\n");
}

static void busManagementMenu(void)
{
    int c;

    do
    {
        printf("\n--- BUS MANAGEMENT ---\n1. View all buses\n2. Add bus\n3. Assign/reassign driver\n4. Edit bus\n5. Remove bus\n0. Back\n");
        c = readInt("Choice: ");
        if (c == 1) listBuses();
        else if (c == 2) addBus();
        else if (c == 3) assignBusDriver();
        else if (c == 4) editBus();
        else if (c == 5) removeBus();
        else if (c != 0) printf("Invalid choice.\n");
        if (c != 0) pressEnter();
    } while (c != 0 && !inputEnded);
}

/* ====================== routes ====================== */

static void listRoutes(void)
{
    int i, bi;

    printf("\n========== ROUTE LIST ==========\n");
    if (!routeCount)
    {
        printf("No routes have been added.\n");
        return;
    }
    for (i = 0; i < routeCount; i++)
    {
        bi = findBusById(routes[i].busId);
        printf("Route ID: %d | %s -> %s | %.1f km | %.1f min | Tk %.2f | Bus ID: %d | %s\n",
               routes[i].id, routes[i].start, routes[i].destination, routes[i].distance,
               routes[i].duration, routes[i].fare, routes[i].busId,
               routes[i].active ? "ACTIVE" : "INACTIVE");
        if (bi >= 0) printf("   Bus: %s\n", buses[bi].busName);
    }
}

static void addRoute(void)
{
    Route r;
    int busId;

    if (routeCount >= MAX_ROUTES)
    {
        printf("Route storage is full.\n");
        return;
    }
    memset(&r, 0, sizeof(r));
    r.id = nextRouteId();
    printf("\n--- ADD ROUTE ---\nStarting point: ");
    readLine(r.start, NAME_LEN);
    printf("Destination: ");
    readLine(r.destination, NAME_LEN);
    r.distance = readFloat("Distance in km: ");
    r.duration = readFloat("Estimated duration in minutes: ");
    r.fare = readFloat("Fare in taka: ");
    listBuses();
    busId = readInt("Assign this route to Bus ID: ");
    if (!r.start[0] || !r.destination[0] || r.distance <= 0 || r.duration <= 0 ||
        r.fare < 0 || findBusById(busId) < 0)
    {
        printf("Invalid route information. Route was not added.\n");
        return;
    }
    r.busId = busId;
    r.active = 1;
    routes[routeCount++] = r;
    saveRoutes();
    printf("Route added successfully. Route ID: %d\n", r.id);
}

static void editRoute(void)
{
    int id, ri, busId;
    char value[NAME_LEN];
    float v;

    listRoutes();
    id = readInt("Enter Route ID to edit: ");
    ri = findRouteById(id);
    if (ri < 0)
    {
        printf("Route not found.\n");
        return;
    }
    printf("New starting point (Enter to keep): ");
    readLine(value, NAME_LEN);
    if (value[0]) copyText(routes[ri].start, value, NAME_LEN);
    printf("New destination (Enter to keep): ");
    readLine(value, NAME_LEN);
    if (value[0]) copyText(routes[ri].destination, value, NAME_LEN);

    v = readFloat("New distance (0 to keep): ");
    if (v > 0) routes[ri].distance = v;
    v = readFloat("New duration (0 to keep): ");
    if (v > 0) routes[ri].duration = v;
    v = readFloat("New fare (negative to keep): ");
    if (v >= 0) routes[ri].fare = v;

    listBuses();
    busId = readInt("New Bus ID (0 to keep current): ");
    if (busId != 0)
    {
        if (findBusById(busId) >= 0) routes[ri].busId = busId;
        else printf("Bus not found; current bus assignment kept.\n");
    }
    saveRoutes();
    printf("Route updated.\n");
}

static void setRouteStatus(void)
{
    int id, ri, c;

    listRoutes();
    id = readInt("Enter Route ID: ");
    ri = findRouteById(id);
    if (ri < 0)
    {
        printf("Route not found.\n");
        return;
    }
    printf("1. Activate route\n2. Deactivate route\n");
    c = readInt("Choice: ");
    if (c == 1) routes[ri].active = 1;
    else if (c == 2) routes[ri].active = 0;
    else
    {
        printf("Invalid choice.\n");
        return;
    }
    saveRoutes();
    printf("Route status updated.\n");
}

static void routeManagementMenu(void)
{
    int c;

    do
    {
        printf("\n--- ROUTE MANAGEMENT ---\n1. View all routes\n2. Add route\n3. Edit route/fare/bus assignment\n4. Activate/deactivate route\n0. Back\n");
        c = readInt("Choice: ");
        if (c == 1) listRoutes();
        else if (c == 2) addRoute();
        else if (c == 3) editRoute();
        else if (c == 4) setRouteStatus();
        else if (c != 0) printf("Invalid choice.\n");
        if (c != 0) pressEnter();
    } while (c != 0 && !inputEnded);
}

/* ====================== tickets and subscriptions ====================== */

static void viewTickets(void)
{
    int i, ui, bi, ri;

    printf("\n========== BOOKED TICKETS ==========\n");
    if (!ticketCount)
    {
        printf("No tickets have been booked.\n");
        return;
    }
    for (i = 0; i < ticketCount; i++)
    {
        ui = findUserById(tickets[i].passengerId);
        bi = findBusById(tickets[i].busId);
        ri = findRouteById(tickets[i].routeId);
        printf("Ticket ID: %d | Passenger ID: %d | Bus ID: %d | Route ID: %d | Seat: %s | Fare: Tk %.2f\n",
               tickets[i].id, tickets[i].passengerId, tickets[i].busId, tickets[i].routeId,
               tickets[i].femaleSeat ? "Female-reserved" : "Regular", tickets[i].farePaid);
        if (ui >= 0) printf("Passenger: %s\n", users[ui].name);
        if (bi >= 0) printf("Bus: %s\n", buses[bi].busName);
        if (ri >= 0) printf("Route: %s to %s\n", routes[ri].start, routes[ri].destination);
        printf("------------------------------------\n");
    }
}

static void viewSubscriptions(void)
{
    int i, ui, bi, ri;

    printf("\n========== MONTHLY BUS SUBSCRIPTIONS ==========\n");
    if (!subscriptionCount)
    {
        printf("No subscriptions found.\n");
        return;
    }
    for (i = 0; i < subscriptionCount; i++)
    {
        ui = findUserById(subscriptions[i].passengerId);
        bi = findBusById(subscriptions[i].busId);
        ri = findRouteById(subscriptions[i].routeId);
        printf("Passenger ID: %d | Bus ID: %d | Route ID: %d | Monthly fee: Tk %.2f | Status: %s\n",
               subscriptions[i].passengerId, subscriptions[i].busId, subscriptions[i].routeId,
               subscriptions[i].monthlyFee,
               subscriptions[i].active && subscriptions[i].expiryDate > time(NULL) ? "ACTIVE" : "INACTIVE/EXPIRED");
        if (ui >= 0) printf("Passenger: %s\n", users[ui].name);
        if (bi >= 0) printf("Bus: %s\n", buses[bi].busName);
        if (ri >= 0) printf("Route: %s to %s\n", routes[ri].start, routes[ri].destination);
        printf("------------------------------------\n");
    }
}

static void cancelSubscription(void)
{
    int passengerId = readInt("Enter Passenger ID: ");
    int busId = readInt("Enter Bus ID: ");
    int i, found = 0;

    for (i = 0; i < subscriptionCount; i++)
    {
        if (subscriptions[i].passengerId == passengerId && subscriptions[i].busId == busId &&
            subscriptions[i].active)
        {
            subscriptions[i].active = 0;
            found = 1;
        }
    }
    if (found)
    {
        saveSubscriptions();
        printf("Subscription cancelled by administrator.\n");
    }
    else
    {
        printf("Active subscription not found.\n");
    }
}

static void subscriptionManagementMenu(void)
{
    int c;

    do
    {
        printf("\n--- SUBSCRIPTION MANAGEMENT ---\n1. View all subscriptions\n2. Cancel a passenger subscription\n0. Back\n");
        c = readInt("Choice: ");
        if (c == 1) viewSubscriptions();
        else if (c == 2) cancelSubscription();
        else if (c != 0) printf("Invalid choice.\n");
        if (c != 0) pressEnter();
    } while (c != 0 && !inputEnded);
}

/* ====================== safety guidelines ====================== */

static void listGuidelines(void)
{
    int i;
    for (i = 0; i < guidelineCount; i++) printf("%d. %s\n", i + 1, guidelines[i]);
}

/* The passenger module shows these guidelines under "View safety guidelines". */
static void guidelineManagementMenu(void)
{
    int c, i, j;
    char text[TEXT_LEN];

    do
    {
        printf("\n--- SAFETY GUIDELINE MANAGEMENT ---\n1. View guidelines\n2. Add guideline\n3. Edit guideline\n4. Delete guideline\n0. Back\n");
        c = readInt("Choice: ");
        if (c == 1)
        {
            if (!guidelineCount) printf("No guidelines added yet.\n");
            listGuidelines();
        }
        else if (c == 2)
        {
            if (guidelineCount >= MAX_GUIDELINES)
            {
                printf("Guideline limit reached.\n");
            }
            else
            {
                printf("Enter new guideline: ");
                readLine(text, TEXT_LEN);
                if (text[0])
                {
                    copyText(guidelines[guidelineCount++], text, TEXT_LEN);
                    saveGuidelines();
                    printf("Guideline added.\n");
                }
                else printf("A guideline cannot be empty.\n");
            }
        }
        else if (c == 3)
        {
            listGuidelines();
            i = readInt("Guideline number to edit: ") - 1;
            if (i >= 0 && i < guidelineCount)
            {
                printf("New text: ");
                readLine(text, TEXT_LEN);
                if (text[0])
                {
                    copyText(guidelines[i], text, TEXT_LEN);
                    saveGuidelines();
                    printf("Guideline updated.\n");
                }
            }
            else printf("Invalid guideline number.\n");
        }
        else if (c == 4)
        {
            listGuidelines();
            i = readInt("Guideline number to delete: ") - 1;
            if (i >= 0 && i < guidelineCount)
            {
                for (j = i; j < guidelineCount - 1; j++) copyText(guidelines[j], guidelines[j + 1], TEXT_LEN);
                guidelineCount--;
                saveGuidelines();
                printf("Guideline deleted.\n");
            }
            else printf("Invalid guideline number.\n");
        }
        else if (c != 0) printf("Invalid choice.\n");
        if (c != 0) pressEnter();
    } while (c != 0 && !inputEnded);
}

/* ====================== driver operations ====================== */

static void viewDriverOperations(void)
{
    int i, bi, found = 0;

    printf("\n========== DRIVER OPERATIONS ==========\n");
    for (i = 0; i < userCount; i++)
    {
        if (strcmp(users[i].role, ROLE_DRIVER) != 0) continue;
        found = 1;
        printf("\nDriver ID: %d | %s\nTrip status: %s\nMaintenance note: %s\nRating: %.2f/10 (%d ratings)\n",
               users[i].id, users[i].name, users[i].tripStatus, users[i].maintenanceNote,
               users[i].ratingCount ? users[i].ratingTotal / users[i].ratingCount : 0.0f,
               users[i].ratingCount);
        for (bi = 0; bi < busCount; bi++)
            if (buses[bi].driverId == users[i].id)
                printf("Assigned bus: %s (ID %d)\n", buses[bi].busName, buses[bi].id);
    }
    if (!found) printf("No driver accounts found.\n");
}

/* ====================== dashboard summary and panels ====================== */

static void showSummary(void)
{
    int i, passengers = 0, drivers = 0, police = 0, admins = 0, pending = 0, activeSubs = 0;
    int pendingEmergency = 0;

    for (i = 0; i < userCount; i++)
    {
        if (strcmp(users[i].role, ROLE_PASSENGER) == 0) passengers++;
        else if (strcmp(users[i].role, ROLE_DRIVER) == 0) drivers++;
        else if (strcmp(users[i].role, ROLE_POLICE) == 0) police++;
        else if (strcmp(users[i].role, ROLE_ADMIN) == 0) admins++;
    }
    for (i = 0; i < reportCount; i++) if (strcmp(reports[i].status, "Pending") == 0) pending++;
    for (i = 0; i < emergencyReportCount; i++)
        if (strcmp(emergencyReports[i].status, "Pending") == 0) pendingEmergency++;
    for (i = 0; i < subscriptionCount; i++)
        if (subscriptions[i].active && subscriptions[i].expiryDate > time(NULL)) activeSubs++;

    printf("\n============== SAFEPATH ADMIN DASHBOARD ==============\n");
    printf("Passengers: %d | Drivers: %d | Police officers: %d | Administrators: %d\n",
           passengers, drivers, police, admins);
    printf("Buses: %d | Routes: %d | Booked tickets: %d | Active subscriptions: %d\n",
           busCount, routeCount, ticketCount, activeSubs);
    printf("Safety reports: %d (Pending: %d) | Emergency reports: %d (Pending: %d)\n",
           reportCount, pending, emergencyReportCount, pendingEmergency);
    printf("======================================================\n");
}

static void managePassengerMenu(void)
{
    int c;

    do
    {
        printf("\n============= MANAGE PASSENGERS =============\n");
        printf("1. Manage passenger accounts\n");
        printf("2. Manage buses\n");
        printf("3. Manage routes and fares\n");
        printf("4. View booked tickets\n");
        printf("5. Manage monthly subscriptions\n");
        printf("6. Manage passenger safety guidelines\n");
        printf("7. View passenger safety reports\n");
        printf("0. Back to admin panel\n");
        c = readInt("Enter your choice: ");
        if (c == 1) roleAccountMenu(ROLE_PASSENGER);
        else if (c == 2) busManagementMenu();
        else if (c == 3) routeManagementMenu();
        else if (c == 4) viewTickets();
        else if (c == 5) subscriptionManagementMenu();
        else if (c == 6) guidelineManagementMenu();
        else if (c == 7) viewSafetyReportsFromRole(ROLE_PASSENGER);
        else if (c != 0) printf("Invalid choice.\n");
        if (c != 0) pressEnter();
    } while (c != 0 && !inputEnded);
}

static void manageDriverMenu(void)
{
    int c;

    do
    {
        printf("\n=============== MANAGE DRIVERS ===============\n");
        printf("1. Manage driver accounts\n");
        printf("2. View driver trip status, ratings and maintenance notes\n");
        printf("3. Manage buses and assign drivers\n");
        printf("4. View driver safety reports\n");
        printf("0. Back to admin panel\n");
        c = readInt("Enter your choice: ");
        if (c == 1) roleAccountMenu(ROLE_DRIVER);
        else if (c == 2) viewDriverOperations();
        else if (c == 3) busManagementMenu();
        else if (c == 4) viewSafetyReportsFromRole(ROLE_DRIVER);
        else if (c != 0) printf("Invalid choice.\n");
        if (c != 0) pressEnter();
    } while (c != 0 && !inputEnded);
}

static void managePoliceMenu(void)
{
    int c;

    do
    {
        printf("\n============== MANAGE POLICE ==============\n");
        printf("1. Manage police accounts\n");
        printf("2. View all safety reports (passengers and drivers)\n");
        printf("3. Search safety report by ID\n");
        printf("4. Update safety report status\n");
        printf("5. Emergency reports dashboard\n");
        printf("6. Update emergency report status\n");
        printf("7. View all registered accounts (all roles)\n");
        printf("0. Back to admin panel\n");
        c = readInt("Enter your choice: ");
        if (c == 1) roleAccountMenu(ROLE_POLICE);
        else if (c == 2) viewAllSafetyReports();
        else if (c == 3) searchSafetyReport();
        else if (c == 4) updateSafetyReportStatus();
        else if (c == 5) viewEmergencyDashboard();
        else if (c == 6) updateEmergencyReportStatus();
        else if (c == 7) showAllUsers();
        else if (c != 0) printf("Invalid choice.\n");
        if (c != 0) pressEnter();
    } while (c != 0 && !inputEnded);
}

/* The admin dashboard: three management panels and logout. */
static void adminMenu(void)
{
    int c;

    do
    {
        showSummary();
        printf("\n====================================================\n");
        printf("              SAFEPATH ADMIN PANEL\n");
        printf("====================================================\n");
        printf("1. Manage Passenger\n");
        printf("2. Manage Driver\n");
        printf("3. Manage Police\n");
        printf("4. Logout\n");
        c = readInt("Choose a section: ");
        if (c == 1) managePassengerMenu();
        else if (c == 2) manageDriverMenu();
        else if (c == 3) managePoliceMenu();
        else if (c == 4) printf("Administrator logged out.\n");
        else printf("Invalid choice.\n");
    } while (c != 4 && !inputEnded);
}

/* Admin registration / login screen, called from the main menu. */
void adminModule(void)
{
    int choice;
    int adminId;

    do
    {
        printf("\n====================================\n");
        printf("          SAFEPATH - ADMIN\n");
        printf("====================================\n");
        printf("1. Administrator registration\n");
        printf("2. Administrator login\n");
        printf("0. Back to main menu\n");
        choice = readInt("Enter your choice: ");

        if (choice == 1)
        {
            registerAdmin();
        }
        else if (choice == 2)
        {
            adminId = loginAccount(ROLE_ADMIN, "Administrator Login", "Administrator ");
            if (adminId != -1) adminMenu();
        }
        else if (choice != 0)
        {
            printf("Invalid choice. Please try again.\n");
        }

        if (choice != 0) pressEnter();
    } while (choice != 0 && !inputEnded);
}
