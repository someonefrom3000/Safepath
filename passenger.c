/*
 * passenger.c - SafePath Passenger module.
 * Routes, best-route search, tickets, Pink Buses, driver ratings, safety
 * reports, emergency reports, guidelines, monthly subscriptions, live
 * location and the help chatbot.
 */
#include "shared.h"
#include "reports.h"
#include "chatbot.h"
#include "passenger.h"

#define MAX_LOCATIONS 50

/* Place names used by the best-route (Dijkstra) search. */
static char locations[MAX_LOCATIONS][NAME_LEN];
static int locationCount = 0;

/* ====================== account ====================== */

static void registerPassenger(void)
{
    int id = createAccount(ROLE_PASSENGER, "Passenger Registration", 0,
                           "Not on trip", "No maintenance note");

    if (id != -1)
    {
        printf("\nRegistration successful!\n");
        printf("Your Passenger ID is: %d\n", id);
    }
}

/* ====================== routes ====================== */

static void showRoutes(void)
{
    int i;
    int found = 0;

    printf("\n%-8s %-18s %-18s %-10s %-10s %-10s %-8s\n", "Route", "From", "To", "Distance", "Minutes", "Fare", "Bus ID");
    printf("------------------------------------------------------------------------------------------\n");

    for (i = 0; i < routeCount; i++)
    {
        if (routes[i].active == 1)
        {
            printf("%-8d %-18s %-18s %-10.1f %-10.1f %-10.2f %-8d\n", routes[i].id, routes[i].start,
                   routes[i].destination, routes[i].distance, routes[i].duration, routes[i].fare, routes[i].busId);
            found = 1;
        }
    }

    if (!found) printf("No active routes are available right now.\n");
}

static void showDriverProfiles(void)
{
    int i;
    int found = 0;

    printf("\n--- Driver Profiles ---\n");
    for (i = 0; i < userCount; i++)
    {
        if (strcmp(users[i].role, ROLE_DRIVER) == 0)
        {
            float average = 0.0f;
            if (users[i].ratingCount > 0) average = users[i].ratingTotal / users[i].ratingCount;
            printf("Driver ID: %d | Name: %s | Average rating: %.2f/10 | Trip status: %s\n",
                   users[i].id, users[i].name, average, users[i].tripStatus);
            found = 1;
        }
    }
    if (!found) printf("No driver profiles are available.\n");
}

static void searchDirectRoutes(void)
{
    char start[NAME_LEN];
    char destination[NAME_LEN];
    int i;
    int found = 0;

    printf("\nEnter starting location: ");
    readLine(start, NAME_LEN);
    printf("Enter destination: ");
    readLine(destination, NAME_LEN);

    printf("\n--- Matching Direct Routes ---\n");
    for (i = 0; i < routeCount; i++)
    {
        if (routes[i].active == 1 && strcmp(routes[i].start, start) == 0 &&
            strcmp(routes[i].destination, destination) == 0)
        {
            int busIndex = findBusById(routes[i].busId);
            printf("Route ID: %d | %s to %s | Distance: %.1f km | Time: %.1f min | Fare: %.2f taka",
                   routes[i].id, routes[i].start, routes[i].destination, routes[i].distance,
                   routes[i].duration, routes[i].fare);
            if (busIndex != -1) printf(" | Bus: %s (%s)", buses[busIndex].busName, buses[busIndex].busType);
            printf("\n");
            found = 1;
        }
    }

    if (!found) printf("No direct active route was found for those locations.\n");
}

/* Return the number of a place name, adding the name to the list if it is new. */
static int getLocationIndex(const char name[])
{
    int i;
    for (i = 0; i < locationCount; i++)
    {
        if (strcmp(locations[i], name) == 0) return i;
    }

    if (locationCount >= MAX_LOCATIONS) return -1;
    copyText(locations[locationCount], name, NAME_LEN);
    locationCount++;
    return locationCount - 1;
}

static void buildLocationList(void)
{
    int i;
    locationCount = 0;
    for (i = 0; i < routeCount; i++)
    {
        if (routes[i].active == 1)
        {
            getLocationIndex(routes[i].start);
            getLocationIndex(routes[i].destination);
        }
    }
}

/* The value that the chosen recommendation type tries to minimise. */
static float routeCost(const Route *route, int preference)
{
    if (preference == 1) return route->distance;
    if (preference == 2) return route->duration;
    return route->fare;
}

/* Best route using Dijkstra's algorithm (shortest distance, time or fare). */
static void findBestRoute(void)
{
    char startName[NAME_LEN];
    char endName[NAME_LEN];
    int preference;
    int source;
    int target;
    int i;
    int j;
    int current;
    int next;
    int visited[MAX_LOCATIONS] = {0};
    int previous[MAX_LOCATIONS];
    float distance[MAX_LOCATIONS];
    static float weight[MAX_LOCATIONS][MAX_LOCATIONS];
    float infinity = 1000000000.0f;

    printf("\nEnter starting location: ");
    readLine(startName, NAME_LEN);
    printf("Enter destination: ");
    readLine(endName, NAME_LEN);

    printf("\nChoose recommendation type:\n");
    printf("1. Shortest distance\n");
    printf("2. Shortest travel time\n");
    printf("3. Lowest fare\n");
    preference = readInt("Your choice: ");

    if (preference < 1 || preference > 3)
    {
        printf("Invalid recommendation type.\n");
        return;
    }

    buildLocationList();
    source = getLocationIndex(startName);
    target = getLocationIndex(endName);

    if (source == -1 || target == -1 || source == target)
    {
        printf("The locations are invalid or identical.\n");
        return;
    }

    for (i = 0; i < MAX_LOCATIONS; i++)
    {
        distance[i] = infinity;
        previous[i] = -1;
        for (j = 0; j < MAX_LOCATIONS; j++) weight[i][j] = infinity;
    }

    for (i = 0; i < routeCount; i++)
    {
        int from;
        int to;
        float cost;

        if (routes[i].active != 1) continue;
        from = getLocationIndex(routes[i].start);
        to = getLocationIndex(routes[i].destination);
        cost = routeCost(&routes[i], preference);

        if (from >= 0 && to >= 0 && cost < weight[from][to]) weight[from][to] = cost;
    }

    distance[source] = 0.0f;

    for (i = 0; i < locationCount; i++)
    {
        float smallest = infinity;
        current = -1;

        for (j = 0; j < locationCount; j++)
        {
            if (!visited[j] && distance[j] < smallest)
            {
                smallest = distance[j];
                current = j;
            }
        }

        if (current == -1) break;
        if (current == target) break;
        visited[current] = 1;

        for (next = 0; next < locationCount; next++)
        {
            if (weight[current][next] < infinity && !visited[next])
            {
                if (distance[current] + weight[current][next] < distance[next])
                {
                    distance[next] = distance[current] + weight[current][next];
                    previous[next] = current;
                }
            }
        }
    }

    if (distance[target] >= infinity)
    {
        printf("No connected route was found between these locations.\n");
        return;
    }

    {
        int path[MAX_LOCATIONS];
        int pathCount = 0;
        int node = target;

        while (node != -1 && pathCount < MAX_LOCATIONS)
        {
            path[pathCount] = node;
            pathCount++;
            node = previous[node];
        }

        printf("\n--- Recommended Route ---\n");
        for (i = pathCount - 1; i >= 0; i--)
        {
            printf("%s", locations[path[i]]);
            if (i > 0) printf(" -> ");
        }
        printf("\nTotal selected cost: %.2f", distance[target]);

        if (preference == 1) printf(" km\n");
        else if (preference == 2) printf(" minutes\n");
        else printf(" taka\n");

        printf("\nAvailable route segments:\n");
        for (i = pathCount - 1; i > 0; i--)
        {
            int from = path[i];
            int to = path[i - 1];
            int best = -1;
            int r;

            /* If several routes join the same two places, show the one that
               was actually used for the recommendation (the cheapest choice). */
            for (r = 0; r < routeCount; r++)
            {
                if (routes[r].active == 1 && strcmp(routes[r].start, locations[from]) == 0 &&
                    strcmp(routes[r].destination, locations[to]) == 0)
                {
                    if (best == -1 || routeCost(&routes[r], preference) < routeCost(&routes[best], preference))
                        best = r;
                }
            }
            if (best != -1)
                printf("%s to %s | Route ID: %d | Fare: %.2f taka | Bus ID: %d\n", routes[best].start,
                       routes[best].destination, routes[best].id, routes[best].fare, routes[best].busId);
            else
                printf("%s to %s | Segment details unavailable.\n", locations[from], locations[to]);
        }
    }
}

/* ====================== tickets and buses ====================== */

static void bookTicket(int passengerId)
{
    int routeId;
    int routeIndex;
    int busIndex;
    int seatChoice;
    Ticket newTicket;

    if (ticketCount >= MAX_TICKETS)
    {
        printf("Ticket storage is full. Booking is unavailable.\n");
        return;
    }

    showRoutes();
    routeId = readInt("\nEnter the Route ID you want to book: ");
    routeIndex = findRouteById(routeId);

    if (routeIndex == -1 || routes[routeIndex].active != 1)
    {
        printf("Invalid or inactive route.\n");
        return;
    }

    busIndex = findBusById(routes[routeIndex].busId);
    if (busIndex == -1)
    {
        printf("The bus assigned to this route was not found.\n");
        return;
    }

    if (buses[busIndex].availableSeats <= 0)
    {
        printf("Sorry, no seats are available on this bus.\n");
        return;
    }

    memset(&newTicket, 0, sizeof(newTicket));
    printf("\n1. Regular seat\n");
    printf("2. Female-reserved seat\n");
    seatChoice = readInt("Choose your seat type: ");

    if (seatChoice == 1)
    {
        if (buses[busIndex].availableSeats - buses[busIndex].availableFemaleSeats <= 0)
        {
            printf("No regular seats are available.\n");
            return;
        }
        newTicket.femaleSeat = 0;
    }
    else if (seatChoice == 2)
    {
        printf("Female-reserved seats are intended for female passengers.\n");
        if (!readYesNo("If this seat category applies to you, type Y to continue: "))
        {
            printf("Female-reserved seat booking cancelled.\n");
            return;
        }

        if (buses[busIndex].availableFemaleSeats <= 0)
        {
            printf("No female-reserved seats are available.\n");
            return;
        }
        newTicket.femaleSeat = 1;
    }
    else
    {
        printf("Invalid seat choice.\n");
        return;
    }

    newTicket.id = nextTicketId();
    newTicket.passengerId = passengerId;
    newTicket.busId = buses[busIndex].id;
    newTicket.routeId = routes[routeIndex].id;
    newTicket.farePaid = routes[routeIndex].fare;

    buses[busIndex].availableSeats--;
    if (newTicket.femaleSeat == 1) buses[busIndex].availableFemaleSeats--;

    tickets[ticketCount] = newTicket;
    ticketCount++;
    saveTickets();
    saveBuses();

    printf("\nTicket booked successfully!\n");
    printf("Ticket ID: %d\n", newTicket.id);
    printf("Bus: %s\n", buses[busIndex].busName);
    printf("Fare: %.2f taka\n", newTicket.farePaid);
}

static void showMyTickets(int passengerId)
{
    int i;
    int found = 0;

    printf("\n--- My Booked Tickets ---\n");
    for (i = 0; i < ticketCount; i++)
    {
        if (tickets[i].passengerId == passengerId)
        {
            int routeIndex = findRouteById(tickets[i].routeId);
            int busIndex = findBusById(tickets[i].busId);

            printf("\nTicket ID: %d\n", tickets[i].id);
            printf("Fare paid: %.2f taka\n", tickets[i].farePaid);
            printf("Seat type: %s\n", tickets[i].femaleSeat ? "Female-reserved" : "Regular");
            if (routeIndex != -1)
                printf("Journey: %s to %s\n", routes[routeIndex].start, routes[routeIndex].destination);
            if (busIndex != -1) printf("Bus: %s\n", buses[busIndex].busName);
            found = 1;
        }
    }

    if (!found) printf("You have not booked any tickets yet.\n");
}

static void findPinkBuses(void)
{
    int i;
    int found = 0;

    printf("\n--- Available Pink Buses ---\n");
    for (i = 0; i < busCount; i++)
    {
        if (isPinkBus(&buses[i]))
        {
            printf("Bus ID: %d | Name: %s | Available seats: %d/%d | Female-reserved seats: %d/%d | Driver ID: %d\n",
                   buses[i].id, buses[i].busName, buses[i].availableSeats, buses[i].totalSeats,
                   buses[i].availableFemaleSeats, buses[i].femaleSeats, buses[i].driverId);
            found = 1;
        }
    }

    if (!found) printf("No Pink Buses are currently registered.\n");
}

static void rateDriver(void)
{
    int driverId;
    int driverIndex;
    int rating;

    showDriverProfiles();
    driverId = readInt("\nEnter the Driver ID you want to rate: ");
    driverIndex = findUserById(driverId);

    if (driverIndex == -1 || strcmp(users[driverIndex].role, ROLE_DRIVER) != 0)
    {
        printf("Driver not found. Please check the ID.\n");
        return;
    }

    rating = readInt("Give a rating from 1 to 10: ");
    if (rating < 1 || rating > 10)
    {
        printf("Rating must be between 1 and 10.\n");
        return;
    }

    users[driverIndex].ratingTotal += (float)rating;
    users[driverIndex].ratingCount++;
    saveUsers();
    printf("Thank you! Your rating has been saved.\n");
}

/* ====================== safety, emergency and guidelines ====================== */

static void submitSafetyReport(int passengerId)
{
    int id;

    printf("\n--- Submit Safety Report ---\n");
    id = createSafetyReport(passengerId);
    if (id != -1)
    {
        printf("Your safety report has been submitted.\n");
        printf("Your Report ID is: %d\n", id);
        printf("Use 'View my reports and their status' to follow it.\n");
    }
}

static void submitEmergencyReport(int passengerId)
{
    int id;

    printf("\n--- Report an Emergency ---\n");
    id = createEmergencyReport(passengerId);
    if (id != -1)
    {
        printf("\nYour emergency report has been sent to the police.\n");
        printf("Your Emergency ID is: %d\n", id);
    }
}

static void showMyReports(int passengerId)
{
    viewMySafetyReports(passengerId);
    viewMyEmergencyReports(passengerId);
}

static void showGuidelines(void)
{
    int i;

    printf("\n--- Passenger Safety Guidelines ---\n");
    for (i = 0; i < guidelineCount; i++) printf("%d. %s\n", i + 1, guidelines[i]);
    if (guidelineCount == 0) printf("No safety guidelines have been added yet.\n");
}

/* ====================== monthly subscription ====================== */

/* Monthly plan price: two trips a day for 30 days at the route's regular fare. */
static float calculateMonthlyFee(float oneWayFare)
{
    return oneWayFare * 2.0f * 30.0f;
}

static void showMonthlyBusPlans(void)
{
    int i, busIndex, found = 0;

    printf("\n--- Monthly Unlimited Ride Plans ---\n");
    printf("%-9s %-18s %-16s %-16s %-14s\n", "Route ID", "Bus", "From", "To", "Monthly Fee");
    printf("----------------------------------------------------------------------------\n");
    for (i = 0; i < routeCount; i++)
    {
        if (routes[i].active != 1) continue;
        busIndex = findBusById(routes[i].busId);
        if (busIndex == -1) continue;
        printf("%-9d %-18s %-16s %-16s Tk %.2f\n", routes[i].id, buses[busIndex].busName,
               routes[i].start, routes[i].destination, calculateMonthlyFee(routes[i].fare));
        found = 1;
    }
    if (!found) printf("No active bus plans are available.\n");
    printf("\nEach plan allows unlimited rides on the selected bus for 30 days.\n");
}

static void subscribeToBus(int passengerId)
{
    int routeId, routeIndex, busIndex, i;
    Subscription newSubscription;

    if (subscriptionCount >= MAX_SUBSCRIPTIONS)
    {
        printf("Subscription storage is full.\n");
        return;
    }

    showMonthlyBusPlans();
    routeId = readInt("\nEnter the Route ID you want to subscribe to: ");
    routeIndex = findRouteById(routeId);
    if (routeIndex == -1 || routes[routeIndex].active != 1)
    {
        printf("Invalid or unavailable route.\n");
        return;
    }
    busIndex = findBusById(routes[routeIndex].busId);
    if (busIndex == -1)
    {
        printf("Bus information was not found.\n");
        return;
    }

    for (i = 0; i < subscriptionCount; i++)
    {
        if (subscriptions[i].passengerId == passengerId &&
            subscriptions[i].busId == routes[routeIndex].busId &&
            subscriptions[i].active && subscriptions[i].expiryDate > time(NULL))
        {
            printf("You already have an active subscription for this bus.\n");
            return;
        }
    }

    memset(&newSubscription, 0, sizeof(newSubscription));
    newSubscription.passengerId = passengerId;
    newSubscription.busId = routes[routeIndex].busId;
    newSubscription.routeId = routeId;
    newSubscription.monthlyFee = calculateMonthlyFee(routes[routeIndex].fare);
    newSubscription.startDate = time(NULL);
    newSubscription.expiryDate = newSubscription.startDate + (time_t)(30 * 24 * 60 * 60);
    newSubscription.active = 1;

    printf("\nBus: %s\n", buses[busIndex].busName);
    printf("Route: %s to %s\n", routes[routeIndex].start, routes[routeIndex].destination);
    printf("Monthly fee: Tk %.2f\n", newSubscription.monthlyFee);
    printf("Validity: 30 days with unlimited rides\n");

    if (!readYesNo("Confirm subscription? (Y/N): "))
    {
        printf("Subscription cancelled.\n");
        return;
    }

    subscriptions[subscriptionCount++] = newSubscription;
    saveSubscriptions();
    printf("Subscription activated successfully! Enjoy unlimited rides for 30 days.\n");
}

static void viewMySubscription(int passengerId)
{
    int i, busIndex, found = 0;
    time_t now = time(NULL);
    char timeText[40];

    printf("\n--- My Bus Subscriptions ---\n");
    for (i = 0; i < subscriptionCount; i++)
    {
        if (subscriptions[i].passengerId != passengerId || !subscriptions[i].active) continue;
        busIndex = findBusById(subscriptions[i].busId);
        if (subscriptions[i].expiryDate <= now)
        {
            printf("Subscription for Bus ID %d has expired.\n", subscriptions[i].busId);
            continue;
        }
        printf("Bus: %s | Bus ID: %d\n", busIndex == -1 ? "Unknown" : buses[busIndex].busName,
               subscriptions[i].busId);
        printf("Route ID: %d | Monthly fee: Tk %.2f\n", subscriptions[i].routeId, subscriptions[i].monthlyFee);
        formatTimeValue(subscriptions[i].startDate, timeText, sizeof(timeText));
        printf("Start: %s\n", timeText);
        formatTimeValue(subscriptions[i].expiryDate, timeText, sizeof(timeText));
        printf("Expires: %s\n", timeText);
        printf("Status: ACTIVE - Unlimited rides\n\n");
        found = 1;
    }
    if (!found) printf("You do not have any active subscriptions.\n");
}

static void cancelMySubscription(int passengerId)
{
    int i, choice, count = 0, busIndex;
    static int activeIndexes[MAX_SUBSCRIPTIONS];
    time_t now = time(NULL);

    printf("\n--- Cancel Subscription ---\n");
    for (i = 0; i < subscriptionCount; i++)
    {
        if (subscriptions[i].passengerId == passengerId && subscriptions[i].active &&
            subscriptions[i].expiryDate > now)
        {
            busIndex = findBusById(subscriptions[i].busId);
            printf("%d. %s (Bus ID: %d)\n", count + 1,
                   busIndex == -1 ? "Unknown bus" : buses[busIndex].busName, subscriptions[i].busId);
            activeIndexes[count++] = i;
        }
    }
    if (count == 0)
    {
        printf("You have no active subscriptions to cancel.\n");
        return;
    }
    choice = readInt("Choose subscription number to cancel (0 to go back): ");
    if (choice == 0) return;
    if (choice < 1 || choice > count)
    {
        printf("Invalid selection.\n");
        return;
    }
    subscriptions[activeIndexes[choice - 1]].active = 0;
    saveSubscriptions();
    printf("Your subscription has been cancelled.\n");
}

static void monthlySubscriptionMenu(int passengerId)
{
    int choice;
    do
    {
        printf("\n===== MONTHLY BUS SUBSCRIPTION =====\n");
        printf("1. View all buses and monthly fees\n");
        printf("2. Subscribe to a bus\n");
        printf("3. View my subscription\n");
        printf("4. Cancel my subscription\n");
        printf("0. Back to passenger menu\n");
        choice = readInt("Enter your choice: ");
        if (choice == 1) showMonthlyBusPlans();
        else if (choice == 2) subscribeToBus(passengerId);
        else if (choice == 3) viewMySubscription(passengerId);
        else if (choice == 4) cancelMySubscription(passengerId);
        else if (choice != 0) printf("Invalid choice.\n");
        if (choice != 0) pressEnter();
    } while (choice != 0 && !inputEnded);
}

/* ====================== live location ====================== */

/* Open the Google Maps website in the web browser. */
static void showMyLiveLocation(void)
{
    int status;

    printf("\nOpening Google Maps in your web browser...\n");
    printf("An internet connection is required to use Google Maps.\n");

#ifdef _WIN32
    status = system("start \"\" \"https://www.google.com/maps\"");
#elif defined(__APPLE__)
    status = system("open https://www.google.com/maps");
#else
    status = system("xdg-open https://www.google.com/maps");
#endif

    if (status != 0)
        printf("Could not open the browser automatically. Open https://www.google.com/maps yourself.\n");
}

/* ====================== dashboard ====================== */

static void passengerMenu(int passengerId)
{
    int choice;

    do
    {
        printf("\n====================================\n");
        printf("          PASSENGER MENU\n");
        printf("====================================\n");
        printf("1. View all available routes\n");
        printf("2. Search direct routes\n");
        printf("3. Find best route (Dijkstra)\n");
        printf("4. Book a ticket\n");
        printf("5. View my tickets\n");
        printf("6. Find Pink Buses\n");
        printf("7. View driver profiles and ratings\n");
        printf("8. Rate a driver\n");
        printf("9. Submit a safety report\n");
        printf("10. View safety guidelines\n");
        printf("11. Where Am I? (Open Google Maps)\n");
        printf("12. Monthly Bus Subscription (Unlimited Rides)\n");
        printf("13. SafePath Help Chatbot\n");
        printf("14. Report an emergency\n");
        printf("15. View my reports and their status\n");
        printf("0. Logout\n");
        choice = readInt("Enter your choice: ");

        if (choice == 1) showRoutes();
        else if (choice == 2) searchDirectRoutes();
        else if (choice == 3) findBestRoute();
        else if (choice == 4) bookTicket(passengerId);
        else if (choice == 5) showMyTickets(passengerId);
        else if (choice == 6) findPinkBuses();
        else if (choice == 7) showDriverProfiles();
        else if (choice == 8) rateDriver();
        else if (choice == 9) submitSafetyReport(passengerId);
        else if (choice == 10) showGuidelines();
        else if (choice == 11) showMyLiveLocation();
        else if (choice == 12) monthlySubscriptionMenu(passengerId);
        else if (choice == 13) safePathChatbot();
        else if (choice == 14) submitEmergencyReport(passengerId);
        else if (choice == 15) showMyReports(passengerId);
        else if (choice == 0) printf("You have logged out.\n");
        else printf("Invalid choice. Please select an option from the menu.\n");

        if (choice != 0) pressEnter();
    }
    while (choice != 0 && !inputEnded);
}

/* Passenger registration / login screen, called from the main menu. */
void passengerModule(void)
{
    int choice;
    int passengerId;

    do
    {
        printf("\n====================================\n");
        printf("       SAFEPATH - PASSENGER\n");
        printf("====================================\n");
        printf("1. Register as a passenger\n");
        printf("2. Passenger login\n");
        printf("0. Back to main menu\n");
        choice = readInt("Enter your choice: ");

        if (choice == 1)
        {
            registerPassenger();
        }
        else if (choice == 2)
        {
            passengerId = loginAccount(ROLE_PASSENGER, "Passenger Login", "");
            if (passengerId != -1) passengerMenu(passengerId);
        }
        else if (choice != 0)
        {
            printf("Invalid choice. Please try again.\n");
        }

        if (choice != 0) pressEnter();
    }
    while (choice != 0 && !inputEnded);
}
