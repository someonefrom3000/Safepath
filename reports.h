/*
 * reports.h - safety reports and emergency reports shared by all modules.
 *
 *  Passenger / Driver  -> create reports and follow their status
 *  Police / Admin      -> view, search, filter and update reports
 */
#ifndef SAFEPATH_REPORTS_H
#define SAFEPATH_REPORTS_H

#include "shared.h"

/* ----- safety reports ----- */
int createSafetyReport(int reporterId);                 /* returns report id or -1 */
void printReport(int reportIndex);
void viewAllSafetyReports(void);
void viewSafetyReportsFromRole(const char role[]);      /* e.g. only passenger reports */
void viewMySafetyReports(int userId);
void searchSafetyReport(void);
void filterSafetyReportsByStatus(void);
void updateSafetyReportStatus(void);

/* ----- emergency reports ----- */
int createEmergencyReport(int reporterId);              /* returns emergency id or -1 */
void printEmergencyReport(int index);
void viewEmergencyDashboard(void);
void viewMyEmergencyReports(int userId);
void searchEmergencyReport(void);
void updateEmergencyReportStatus(void);

#endif
