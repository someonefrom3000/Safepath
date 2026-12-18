/*
 * shared.h - SafePath shared data types, global data and common functions.
 *
 * Every module (passenger, driver, police, admin) uses the SAME arrays and
 * the SAME data files, so a change made by one actor (for example, an admin
 * adding a bus) is immediately visible to the others.
 *
 * IMPORTANT: the struct layouts below are identical to the original four
 * modules, so data files created earlier (users.dat, buses.dat ...) still
 * work when copied into the "data" folder.
 */
#ifndef SAFEPATH_SHARED_H
#define SAFEPATH_SHARED_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---------- limits ---------- */
#define MAX_USERS 500
#define MAX_BUSES 100
#define MAX_ROUTES 100
#define MAX_TICKETS 500
#define MAX_REPORTS 300
#define MAX_GUIDELINES 100
#define MAX_SUBSCRIPTIONS 500
#define MAX_EMERGENCY_REPORTS 300
#define NAME_LEN 50
#define TEXT_LEN 200
#define LOCATION_LEN 100
#define CONTACT_LEN 30
#define PASSWORD_HASH_LEN 32

/* ---------- roles ---------- */
#define ROLE_PASSENGER "passenger"
#define ROLE_DRIVER "driver"
#define ROLE_POLICE "police"
#define ROLE_ADMIN "admin"

/* ---------- data files (all kept inside the data folder) ---------- */
#define DATA_DIR "data"
#define FILE_USERS DATA_DIR "/users.dat"
#define FILE_PASSWORDS DATA_DIR "/passwords.dat"
#define FILE_BUSES DATA_DIR "/buses.dat"
#define FILE_ROUTES DATA_DIR "/routes.dat"
#define FILE_TICKETS DATA_DIR "/tickets.dat"
#define FILE_REPORTS DATA_DIR "/reports.dat"
#define FILE_GUIDES DATA_DIR "/guides.dat"
#define FILE_SUBSCRIPTIONS DATA_DIR "/subscriptions.dat"
#define FILE_EMERGENCY DATA_DIR "/emergency_reports.dat"

/* ---------- structures ---------- */
typedef struct
{
    int id;
    char name[NAME_LEN];
    char username[NAME_LEN];
    char password[NAME_LEN];      /* only used by very old accounts; normally empty */
    char role[20];
    float ratingTotal;
    int ratingCount;
    char tripStatus[30];
    char maintenanceNote[TEXT_LEN];
} User;

typedef struct
{
    int userId;
    unsigned char hash[PASSWORD_HASH_LEN];
} PasswordRecord;

typedef struct
{
    int id;
    char busName[NAME_LEN];
    char busType[20];
    int totalSeats;
    int availableSeats;
    int femaleSeats;
    int availableFemaleSeats;
    int driverId;
} Bus;

typedef struct
{
    int id;
    char start[NAME_LEN];
    char destination[NAME_LEN];
    float distance;
    float duration;
    float fare;
    int busId;
    int active;
} Route;

typedef struct
{
    int id;
    int passengerId;
    int busId;
    int routeId;
    int femaleSeat;
    float farePaid;
} Ticket;

typedef struct
{
    int passengerId;
    int busId;
    int routeId;
    float monthlyFee;
    time_t startDate;
    time_t expiryDate;
    int active;
} Subscription;

typedef struct
{
    int id;
    int reporterId;
    char against[NAME_LEN];
    char description[TEXT_LEN];
    char status[40];
    char reportTime[40];
} Report;

typedef struct
{
    int id;
    int reporterId;
    char reporterName[NAME_LEN];
    char reporterRole[20];
    char emergencyType[50];
    char description[TEXT_LEN];
    char location[LOCATION_LEN];
    char contact[CONTACT_LEN];
    char status[30];
    char reportTime[40];
} EmergencyReport;

/* ---------- shared global data (defined in shared.c) ---------- */
extern User users[MAX_USERS];
extern PasswordRecord passwordRecords[MAX_USERS];
extern Bus buses[MAX_BUSES];
extern Route routes[MAX_ROUTES];
extern Ticket tickets[MAX_TICKETS];
extern Report reports[MAX_REPORTS];
extern Subscription subscriptions[MAX_SUBSCRIPTIONS];
extern EmergencyReport emergencyReports[MAX_EMERGENCY_REPORTS];
extern char guidelines[MAX_GUIDELINES][TEXT_LEN];

extern int userCount;
extern int passwordRecordCount;
extern int busCount;
extern int routeCount;
extern int ticketCount;
extern int reportCount;
extern int subscriptionCount;
extern int emergencyReportCount;
extern int guidelineCount;

/* Set to 1 when the keyboard input ends (Ctrl+Z / Ctrl+D / closed pipe). */
extern int inputEnded;

/* ---------- input / text helpers ---------- */
void copyText(char destination[], const char source[], int size);
void readLine(char text[], int size);
int readInt(const char message[]);
float readFloat(const char message[]);
int readYesNo(const char message[]);
void pressEnter(void);
int equalsIgnoreCase(const char first[], const char second[]);
int startsWithIgnoreCase(const char text[], const char prefix[]);
void currentTimeText(char buffer[], int size);
void formatTimeValue(time_t value, char buffer[], int size);
void secureClear(void *data, size_t length);

/* ---------- data files ---------- */
void ensureDataDirectory(void);
void loadAllData(void);
int saveUsers(void);
int saveBuses(void);
int saveRoutes(void);
int saveTickets(void);
int saveReports(void);
int saveSubscriptions(void);
int saveGuidelines(void);
int saveEmergencyReports(void);

/* ---------- passwords ---------- */
void createPasswordHash(const char password[], unsigned char hash[]);
int verifyPassword(const char password[], const PasswordRecord *record);
int findPasswordRecord(int userId);
int storePasswordHash(int userId, const char password[]);
int savePasswordRecords(void);
void removePasswordRecord(int userId);

/* ---------- lookups and id generators ---------- */
int findUserById(int id);
int findUserByUsername(const char username[]);
int findBusById(int id);
int findRouteById(int id);
int findReportById(int id);
int findBusForDriver(int driverId);
int isPinkBus(const Bus *bus);
int nextUserId(void);
int nextBusId(void);
int nextRouteId(void);
int nextTicketId(void);
int nextReportId(void);
int nextEmergencyId(void);

/* ---------- account registration and login (used by all four roles) ---------- */
/* Returns the new user's id, or -1 if registration failed (message already printed). */
int createAccount(const char role[], const char title[], int strictPassword,
                  const char tripStatus[], const char maintenanceNote[]);
/* Returns the logged-in user's id, or -1 if login failed (message already printed). */
int loginAccount(const char role[], const char title[], const char welcomePrefix[]);

#endif
