/*
 * shared.c - data storage, input helpers, password hashing and the common
 * registration / login code used by every SafePath module.
 */
#include <ctype.h>
#include "shared.h"

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

/* ====================== shared global data ====================== */

User users[MAX_USERS];
PasswordRecord passwordRecords[MAX_USERS];
Bus buses[MAX_BUSES];
Route routes[MAX_ROUTES];
Ticket tickets[MAX_TICKETS];
Report reports[MAX_REPORTS];
Subscription subscriptions[MAX_SUBSCRIPTIONS];
EmergencyReport emergencyReports[MAX_EMERGENCY_REPORTS];
char guidelines[MAX_GUIDELINES][TEXT_LEN];

int userCount = 0;
int passwordRecordCount = 0;
int busCount = 0;
int routeCount = 0;
int ticketCount = 0;
int reportCount = 0;
int subscriptionCount = 0;
int emergencyReportCount = 0;
int guidelineCount = 0;

int inputEnded = 0;

/* ====================== input and text helpers ====================== */

/* Copy text safely: never overflows and always ends with '\0'. */
void copyText(char destination[], const char source[], int size)
{
    if (size <= 0) return;
    strncpy(destination, source, (size_t)size - 1);
    destination[size - 1] = '\0';
}

/* Read one line from the keyboard (without the newline).
   When the input ends, inputEnded is set so that menus can stop. */
void readLine(char text[], int size)
{
    size_t length;
    int ch;

    if (size <= 0) return;
    text[0] = '\0';

    if (fgets(text, size, stdin) == NULL)
    {
        inputEnded = 1;
        text[0] = '\0';
        return;
    }

    length = strlen(text);
    if (length > 0 && text[length - 1] == '\n')
    {
        text[length - 1] = '\0';
    }
    else if (!feof(stdin))
    {
        /* The line was longer than the buffer: throw away the rest of it. */
        while ((ch = getchar()) != '\n' && ch != EOF) { }
    }

    length = strlen(text);
    if (length > 0 && text[length - 1] == '\r') text[length - 1] = '\0';
}

/* Ask for a whole number. Returns 0 if the input has ended, so every
   menu (where 0 means Back/Logout/Exit) finishes instead of looping forever. */
int readInt(const char message[])
{
    char line[100];
    char extra;
    int value;

    while (!inputEnded)
    {
        printf("%s", message);
        fflush(stdout);
        readLine(line, sizeof(line));
        if (inputEnded) return 0;
        if (sscanf(line, "%d %c", &value, &extra) == 1) return value;
        printf("Invalid input. Please enter a whole number.\n");
    }
    return 0;
}

/* Ask for a decimal number. Returns 0 if the input has ended. */
float readFloat(const char message[])
{
    char line[100];
    char extra;
    float value;

    while (!inputEnded)
    {
        printf("%s", message);
        fflush(stdout);
        readLine(line, sizeof(line));
        if (inputEnded) return 0.0f;
        if (sscanf(line, "%f %c", &value, &extra) == 1) return value;
        printf("Invalid input. Please enter a number.\n");
    }
    return 0.0f;
}

/* Ask a yes/no question. Returns 1 only for Y or y. */
int readYesNo(const char message[])
{
    char line[20];

    printf("%s", message);
    fflush(stdout);
    readLine(line, sizeof(line));
    return (line[0] == 'Y' || line[0] == 'y');
}

void pressEnter(void)
{
    char temporary[10];

    if (inputEnded) return;
    printf("\nPress Enter to continue...");
    fflush(stdout);
    readLine(temporary, sizeof(temporary));
}

int equalsIgnoreCase(const char first[], const char second[])
{
    size_t i = 0;

    while (first[i] != '\0' && second[i] != '\0')
    {
        if (tolower((unsigned char)first[i]) != tolower((unsigned char)second[i])) return 0;
        i++;
    }
    return first[i] == second[i];
}

int startsWithIgnoreCase(const char text[], const char prefix[])
{
    size_t i = 0;

    while (prefix[i] != '\0')
    {
        if (text[i] == '\0') return 0;
        if (tolower((unsigned char)text[i]) != tolower((unsigned char)prefix[i])) return 0;
        i++;
    }
    return 1;
}

/* Write the current date and time as text, e.g. 2026-12-10 14:30:00. */
void currentTimeText(char buffer[], int size)
{
    formatTimeValue(time(NULL), buffer, size);
}

/* Convert a time value to readable text (safe even if the value is invalid). */
void formatTimeValue(time_t value, char buffer[], int size)
{
    struct tm *timeInfo = localtime(&value);

    if (timeInfo != NULL && strftime(buffer, (size_t)size, "%Y-%m-%d %H:%M:%S", timeInfo) > 0)
    {
        return;
    }
    copyText(buffer, "Unknown time", size);
}

/* Overwrite sensitive data (passwords) in memory. */
void secureClear(void *data, size_t length)
{
    volatile unsigned char *p = (volatile unsigned char *)data;
    while (length > 0)
    {
        *p++ = 0;
        length--;
    }
}

/* ====================== SHA-256 password hashing ====================== */

typedef struct
{
    unsigned int state[8];
    unsigned long long bitLength;
    unsigned char buffer[64];
    unsigned int bufferLength;
} SHA256Context;

static const unsigned int sha256K[64] =
{
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

static unsigned int rotateRight(unsigned int value, unsigned int bits)
{
    return (value >> bits) | (value << (32 - bits));
}

static void sha256Transform(SHA256Context *context, const unsigned char block[])
{
    unsigned int words[64], a, b, c, d, e, f, g, h, t1, t2;
    unsigned int i;

    for (i = 0; i < 16; i++)
        words[i] = ((unsigned int)block[i*4] << 24) | ((unsigned int)block[i*4+1] << 16) |
                   ((unsigned int)block[i*4+2] << 8) | (unsigned int)block[i*4+3];

    for (i = 16; i < 64; i++)
    {
        unsigned int s0 = rotateRight(words[i-15],7) ^ rotateRight(words[i-15],18) ^ (words[i-15] >> 3);
        unsigned int s1 = rotateRight(words[i-2],17) ^ rotateRight(words[i-2],19) ^ (words[i-2] >> 10);
        words[i] = words[i-16] + s0 + words[i-7] + s1;
    }

    a = context->state[0]; b = context->state[1]; c = context->state[2]; d = context->state[3];
    e = context->state[4]; f = context->state[5]; g = context->state[6]; h = context->state[7];

    for (i = 0; i < 64; i++)
    {
        unsigned int sum1 = rotateRight(e,6) ^ rotateRight(e,11) ^ rotateRight(e,25);
        unsigned int choice = (e & f) ^ (~e & g);
        unsigned int sum0 = rotateRight(a,2) ^ rotateRight(a,13) ^ rotateRight(a,22);
        unsigned int majority = (a & b) ^ (a & c) ^ (b & c);
        t1 = h + sum1 + choice + sha256K[i] + words[i];
        t2 = sum0 + majority;
        h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }

    context->state[0] += a; context->state[1] += b; context->state[2] += c; context->state[3] += d;
    context->state[4] += e; context->state[5] += f; context->state[6] += g; context->state[7] += h;
}

static void sha256Init(SHA256Context *context)
{
    context->state[0] = 0x6a09e667; context->state[1] = 0xbb67ae85;
    context->state[2] = 0x3c6ef372; context->state[3] = 0xa54ff53a;
    context->state[4] = 0x510e527f; context->state[5] = 0x9b05688c;
    context->state[6] = 0x1f83d9ab; context->state[7] = 0x5be0cd19;
    context->bitLength = 0;
    context->bufferLength = 0;
}

static void sha256Update(SHA256Context *context, const unsigned char data[], size_t length)
{
    size_t i;

    for (i = 0; i < length; i++)
    {
        context->buffer[context->bufferLength++] = data[i];
        if (context->bufferLength == 64)
        {
            sha256Transform(context, context->buffer);
            context->bitLength += 512;
            context->bufferLength = 0;
        }
    }
}

static void sha256Final(SHA256Context *context, unsigned char hash[])
{
    unsigned int i = context->bufferLength;

    context->buffer[i++] = 0x80;
    if (i > 56)
    {
        while (i < 64) context->buffer[i++] = 0;
        sha256Transform(context, context->buffer);
        i = 0;
    }
    while (i < 56) context->buffer[i++] = 0;

    context->bitLength += (unsigned long long)context->bufferLength * 8;
    for (i = 0; i < 8; i++)
        context->buffer[63 - i] = (unsigned char)(context->bitLength >> (i * 8));
    sha256Transform(context, context->buffer);

    for (i = 0; i < 8; i++)
    {
        hash[i*4]   = (unsigned char)(context->state[i] >> 24);
        hash[i*4+1] = (unsigned char)(context->state[i] >> 16);
        hash[i*4+2] = (unsigned char)(context->state[i] >> 8);
        hash[i*4+3] = (unsigned char)context->state[i];
    }
}

void createPasswordHash(const char password[], unsigned char hash[])
{
    SHA256Context context;

    sha256Init(&context);
    sha256Update(&context, (const unsigned char *)password, strlen(password));
    sha256Final(&context, hash);
    secureClear(&context, sizeof(context));
}

int verifyPassword(const char password[], const PasswordRecord *record)
{
    unsigned char enteredHash[PASSWORD_HASH_LEN];
    unsigned char difference = 0;
    int i;

    createPasswordHash(password, enteredHash);
    for (i = 0; i < PASSWORD_HASH_LEN; i++) difference |= enteredHash[i] ^ record->hash[i];
    secureClear(enteredHash, sizeof(enteredHash));
    return difference == 0;
}

int findPasswordRecord(int userId)
{
    int i;

    for (i = 0; i < passwordRecordCount; i++)
    {
        if (passwordRecords[i].userId == userId) return i;
    }
    return -1;
}

/* Create or replace the stored hash for a user. Returns 1 on success. */
int storePasswordHash(int userId, const char password[])
{
    int index = findPasswordRecord(userId);

    if (index == -1)
    {
        if (passwordRecordCount >= MAX_USERS) return 0;
        index = passwordRecordCount++;
    }
    passwordRecords[index].userId = userId;
    createPasswordHash(password, passwordRecords[index].hash);
    return 1;
}

int savePasswordRecords(void)
{
    FILE *file = fopen(FILE_PASSWORDS, "wb");

    if (file == NULL)
    {
        printf("Could not save password information.\n");
        return 0;
    }
    if (passwordRecordCount > 0 &&
        fwrite(passwordRecords, sizeof(PasswordRecord), (size_t)passwordRecordCount, file)
        != (size_t)passwordRecordCount)
    {
        fclose(file);
        printf("Could not save password information.\n");
        return 0;
    }
    fclose(file);
    return 1;
}

static void loadPasswordRecords(void)
{
    FILE *file = fopen(FILE_PASSWORDS, "rb");

    passwordRecordCount = 0;
    if (file == NULL) return;

    while (passwordRecordCount < MAX_USERS &&
           fread(&passwordRecords[passwordRecordCount], sizeof(PasswordRecord), 1, file) == 1)
    {
        passwordRecordCount++;
    }
    fclose(file);
}

/* Remove a user's password record (used when an account is deleted). */
void removePasswordRecord(int userId)
{
    int index = findPasswordRecord(userId);
    int i;

    if (index < 0) return;
    for (i = index; i < passwordRecordCount - 1; i++) passwordRecords[i] = passwordRecords[i + 1];
    passwordRecordCount--;
    savePasswordRecords();
}

/* ====================== data files ====================== */

/* Create the data folder if it does not exist yet. */
void ensureDataDirectory(void)
{
#ifdef _WIN32
    _mkdir(DATA_DIR);
#else
    mkdir(DATA_DIR, 0777);
#endif
}

/* Generic loader: the file holds an int count followed by the records.
   If the file is missing or damaged the count becomes 0. */
static int loadArrayFile(const char *name, void *array, size_t itemSize, int maximum)
{
    FILE *file = fopen(name, "rb");
    int count = 0;

    if (file == NULL) return 0;
    if (fread(&count, sizeof(int), 1, file) != 1 || count < 0 || count > maximum) count = 0;
    if (count > 0 && fread(array, itemSize, (size_t)count, file) != (size_t)count) count = 0;
    fclose(file);
    return count;
}

/* Generic saver. Returns 1 on success. */
static int saveArrayFile(const char *name, const void *array, size_t itemSize, int count)
{
    FILE *file = fopen(name, "wb");

    if (file == NULL)
    {
        printf("Could not save %s.\n", name);
        return 0;
    }
    if (fwrite(&count, sizeof(int), 1, file) != 1 ||
        (count > 0 && fwrite(array, itemSize, (size_t)count, file) != (size_t)count))
    {
        fclose(file);
        printf("Could not save %s.\n", name);
        return 0;
    }
    fclose(file);
    return 1;
}

/* Make sure every text field loaded from a file ends with '\0', so a
   damaged file can never cause a read past the end of a string. */
static void terminateLoadedText(void)
{
    int i;

    for (i = 0; i < userCount; i++)
    {
        users[i].name[NAME_LEN - 1] = '\0';
        users[i].username[NAME_LEN - 1] = '\0';
        users[i].password[NAME_LEN - 1] = '\0';
        users[i].role[19] = '\0';
        users[i].tripStatus[29] = '\0';
        users[i].maintenanceNote[TEXT_LEN - 1] = '\0';
    }
    for (i = 0; i < busCount; i++)
    {
        buses[i].busName[NAME_LEN - 1] = '\0';
        buses[i].busType[19] = '\0';
    }
    for (i = 0; i < routeCount; i++)
    {
        routes[i].start[NAME_LEN - 1] = '\0';
        routes[i].destination[NAME_LEN - 1] = '\0';
    }
    for (i = 0; i < reportCount; i++)
    {
        reports[i].against[NAME_LEN - 1] = '\0';
        reports[i].description[TEXT_LEN - 1] = '\0';
        reports[i].status[39] = '\0';
        reports[i].reportTime[39] = '\0';
    }
    for (i = 0; i < emergencyReportCount; i++)
    {
        emergencyReports[i].reporterName[NAME_LEN - 1] = '\0';
        emergencyReports[i].reporterRole[19] = '\0';
        emergencyReports[i].emergencyType[49] = '\0';
        emergencyReports[i].description[TEXT_LEN - 1] = '\0';
        emergencyReports[i].location[LOCATION_LEN - 1] = '\0';
        emergencyReports[i].contact[CONTACT_LEN - 1] = '\0';
        emergencyReports[i].status[29] = '\0';
        emergencyReports[i].reportTime[39] = '\0';
    }
    for (i = 0; i < guidelineCount; i++) guidelines[i][TEXT_LEN - 1] = '\0';
}

/* Load every data file into memory (called once when the program starts). */
void loadAllData(void)
{
    userCount = loadArrayFile(FILE_USERS, users, sizeof(User), MAX_USERS);
    busCount = loadArrayFile(FILE_BUSES, buses, sizeof(Bus), MAX_BUSES);
    routeCount = loadArrayFile(FILE_ROUTES, routes, sizeof(Route), MAX_ROUTES);
    ticketCount = loadArrayFile(FILE_TICKETS, tickets, sizeof(Ticket), MAX_TICKETS);
    reportCount = loadArrayFile(FILE_REPORTS, reports, sizeof(Report), MAX_REPORTS);
    subscriptionCount = loadArrayFile(FILE_SUBSCRIPTIONS, subscriptions, sizeof(Subscription), MAX_SUBSCRIPTIONS);
    guidelineCount = loadArrayFile(FILE_GUIDES, guidelines, sizeof(guidelines[0]), MAX_GUIDELINES);
    emergencyReportCount = loadArrayFile(FILE_EMERGENCY, emergencyReports, sizeof(EmergencyReport), MAX_EMERGENCY_REPORTS);
    loadPasswordRecords();
    terminateLoadedText();
}

int saveUsers(void) { return saveArrayFile(FILE_USERS, users, sizeof(User), userCount); }
int saveBuses(void) { return saveArrayFile(FILE_BUSES, buses, sizeof(Bus), busCount); }
int saveRoutes(void) { return saveArrayFile(FILE_ROUTES, routes, sizeof(Route), routeCount); }
int saveTickets(void) { return saveArrayFile(FILE_TICKETS, tickets, sizeof(Ticket), ticketCount); }
int saveReports(void) { return saveArrayFile(FILE_REPORTS, reports, sizeof(Report), reportCount); }
int saveSubscriptions(void) { return saveArrayFile(FILE_SUBSCRIPTIONS, subscriptions, sizeof(Subscription), subscriptionCount); }
int saveGuidelines(void) { return saveArrayFile(FILE_GUIDES, guidelines, sizeof(guidelines[0]), guidelineCount); }
int saveEmergencyReports(void) { return saveArrayFile(FILE_EMERGENCY, emergencyReports, sizeof(EmergencyReport), emergencyReportCount); }

/* ====================== lookups and id generators ====================== */

int findUserById(int id)
{
    int i;
    for (i = 0; i < userCount; i++) if (users[i].id == id) return i;
    return -1;
}

int findUserByUsername(const char username[])
{
    int i;
    for (i = 0; i < userCount; i++) if (strcmp(users[i].username, username) == 0) return i;
    return -1;
}

int findBusById(int id)
{
    int i;
    for (i = 0; i < busCount; i++) if (buses[i].id == id) return i;
    return -1;
}

int findRouteById(int id)
{
    int i;
    for (i = 0; i < routeCount; i++) if (routes[i].id == id) return i;
    return -1;
}

int findReportById(int id)
{
    int i;
    for (i = 0; i < reportCount; i++) if (reports[i].id == id) return i;
    return -1;
}

/* Index of the bus assigned to a driver, or -1. */
int findBusForDriver(int driverId)
{
    int i;
    for (i = 0; i < busCount; i++) if (buses[i].driverId == driverId) return i;
    return -1;
}

/* A bus is a Pink Bus when its type starts with "pink" (Pink, pink, Pink Bus ...). */
int isPinkBus(const Bus *bus)
{
    return startsWithIgnoreCase(bus->busType, "pink");
}

int nextUserId(void)
{
    int largest = 1000, i;
    for (i = 0; i < userCount; i++) if (users[i].id > largest) largest = users[i].id;
    return largest + 1;
}

int nextBusId(void)
{
    int largest = 100, i;
    for (i = 0; i < busCount; i++) if (buses[i].id > largest) largest = buses[i].id;
    return largest + 1;
}

int nextRouteId(void)
{
    int largest = 1000, i;
    for (i = 0; i < routeCount; i++) if (routes[i].id > largest) largest = routes[i].id;
    return largest + 1;
}

int nextTicketId(void)
{
    int largest = 4000, i;
    for (i = 0; i < ticketCount; i++) if (tickets[i].id > largest) largest = tickets[i].id;
    return largest + 1;
}

int nextReportId(void)
{
    int largest = 5000, i;
    for (i = 0; i < reportCount; i++) if (reports[i].id > largest) largest = reports[i].id;
    return largest + 1;
}

int nextEmergencyId(void)
{
    int largest = 7000, i;
    for (i = 0; i < emergencyReportCount; i++)
        if (emergencyReports[i].id > largest) largest = emergencyReports[i].id;
    return largest + 1;
}

/* ====================== registration and login ====================== */

/*
 * Register a new account for any role.
 *   strictPassword = 1 : password needs 6+ characters and must be confirmed
 *                        (police and admin, as in the original modules)
 *   strictPassword = 0 : any non-empty password (passenger and driver)
 * The password is stored only as a SHA-256 hash.
 */
int createAccount(const char role[], const char title[], int strictPassword,
                  const char tripStatus[], const char maintenanceNote[])
{
    User newUser;
    char password[NAME_LEN];
    char confirm[NAME_LEN];
    const char *error = NULL;
    int oldPasswordCount = passwordRecordCount;
    int result = -1;

    if (userCount >= MAX_USERS || passwordRecordCount >= MAX_USERS)
    {
        printf("Sorry, the user limit has been reached.\n");
        return -1;
    }

    /* memset makes sure no leftover memory is ever written into users.dat. */
    memset(&newUser, 0, sizeof(newUser));
    password[0] = '\0';
    confirm[0] = '\0';

    printf("\n--- %s ---\n", title);
    printf("Enter your full name: ");
    readLine(newUser.name, NAME_LEN);
    printf("Choose a username: ");
    readLine(newUser.username, NAME_LEN);
    if (strictPassword) printf("Create password (minimum 6 characters): ");
    else printf("Choose a password: ");
    readLine(password, NAME_LEN);
    if (strictPassword)
    {
        printf("Confirm password: ");
        readLine(confirm, NAME_LEN);
    }

    if (newUser.name[0] == '\0' || newUser.username[0] == '\0' || password[0] == '\0')
        error = "Name, username and password cannot be empty.";
    else if (findUserByUsername(newUser.username) != -1)
        error = "This username is already taken. Try another one.";
    else if (strictPassword && strlen(password) < 6)
        error = "Password must contain at least 6 characters.";
    else if (strictPassword && strcmp(password, confirm) != 0)
        error = "Passwords do not match. Registration cancelled.";

    if (error == NULL)
    {
        newUser.id = nextUserId();
        copyText(newUser.role, role, 20);
        copyText(newUser.tripStatus, tripStatus, 30);
        copyText(newUser.maintenanceNote, maintenanceNote, TEXT_LEN);
        newUser.ratingTotal = 0.0f;
        newUser.ratingCount = 0;

        if (!storePasswordHash(newUser.id, password))
        {
            error = "Could not create a secure password hash. Registration cancelled.";
        }
        else
        {
            users[userCount] = newUser;
            userCount++;
            if (!savePasswordRecords() || !saveUsers())
            {
                /* Undo everything so the files stay consistent. */
                userCount--;
                passwordRecordCount = oldPasswordCount;
                saveUsers();
                savePasswordRecords();
                error = "Registration could not be completed.";
            }
            else
            {
                result = newUser.id;
            }
        }
    }

    secureClear(password, sizeof(password));
    secureClear(confirm, sizeof(confirm));
    if (error != NULL) printf("%s\n", error);
    return result;
}

/*
 * Log in an account of the given role. Returns the user id or -1.
 * Old accounts that still have a plain-text password are upgraded to a
 * secure hash the first time they log in (an empty password never matches).
 */
int loginAccount(const char role[], const char title[], const char welcomePrefix[])
{
    char username[NAME_LEN];
    char password[NAME_LEN];
    int index, passwordIndex;
    int passwordOk = 0;

    printf("\n--- %s ---\n", title);
    printf("Username: ");
    readLine(username, NAME_LEN);
    printf("Password: ");
    readLine(password, NAME_LEN);

    index = findUserByUsername(username);
    if (index >= 0)
    {
        passwordIndex = findPasswordRecord(users[index].id);
        if (passwordIndex != -1)
        {
            passwordOk = verifyPassword(password, &passwordRecords[passwordIndex]);
        }
        else if (users[index].password[0] != '\0' && strcmp(users[index].password, password) == 0)
        {
            if (storePasswordHash(users[index].id, password) && savePasswordRecords())
            {
                secureClear(users[index].password, sizeof(users[index].password));
                saveUsers();
                passwordOk = 1;
                printf("Your old password record has been upgraded securely.\n");
            }
            else
            {
                secureClear(password, sizeof(password));
                printf("Could not upgrade the old password securely.\n");
                return -1;
            }
        }
    }
    secureClear(password, sizeof(password));

    if (!passwordOk)
    {
        printf("Incorrect username or password.\n");
        return -1;
    }
    if (strcmp(users[index].role, role) != 0)
    {
        printf("This account is not a %s account.\n", role);
        return -1;
    }

    printf("\nWelcome, %s%s!\n", welcomePrefix, users[index].name);
    return users[index].id;
}
