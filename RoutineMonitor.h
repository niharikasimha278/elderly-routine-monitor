

#ifndef ROUTINE_MONITOR_H
#define ROUTINE_MONITOR_H

#include <iostream>
#include <vector>
#include <string>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <algorithm>

#include "Activity.h"
#include "FamilyObserver.h"
#include "WeeklyHistory.h"

using namespace std;

class RoutineMonitor
{
private:
    string profileId;

    vector<FamilyObserver*> familyMembers;
    vector<Activity*> activities;
    vector<string> alertHistory;

    string getCurrentDate() const
    {
        time_t now = time(nullptr);
        tm* localTime = localtime(&now);

        if (localTime == nullptr)
            return "";

        stringstream date;
        date << put_time(localTime, "%Y-%m-%d");
        return date.str();
    }

    string getCurrentTime()
    {
        time_t now = time(nullptr);
        tm* localTime = localtime(&now);

        if (localTime == nullptr)
            return "";

        stringstream currentTime;
        currentTime << put_time(localTime, "%I:%M %p");
        return currentTime.str();
    }

    int convertToMinutes(const string& timeText)
    {
        string value = timeText;

        size_t first = value.find_first_not_of(" \t");
        if (first == string::npos)
            return -1;

        value = value.substr(first);

        size_t last = value.find_last_not_of(" \t");
        value = value.substr(0, last + 1);

        size_t colon = value.find(':');
        if (colon == string::npos)
            return -1;

        try
        {
            int hours = stoi(value.substr(0, colon));

            size_t space = value.find(' ', colon);
            if (space == string::npos)
                return -1;

            int minutes = stoi(value.substr(colon + 1, space - colon - 1));

            string period = value.substr(space + 1);

            transform(period.begin(), period.end(), period.begin(),
                      [](unsigned char c) { return static_cast<char>(toupper(c)); });

            if (hours < 1 || hours > 12 || minutes < 0 || minutes > 59)
                return -1;

            if (period == "AM")
            {
                if (hours == 12)
                    hours = 0;
            }
            else if (period == "PM")
            {
                if (hours != 12)
                    hours += 12;
            }
            else
            {
                return -1;
            }

            return hours * 60 + minutes;
        }
        catch (...)
        {
            return -1;
        }
    }

public:
    explicit RoutineMonitor(const string& id = "P001")
    {
        profileId = id;
    }

    void setProfileId(const string& id)
    {
        profileId = id;
    }

    string getProfileId() const
    {
        return profileId;
    }

    void addObserver(FamilyObserver* member)
    {
        if (member != nullptr)
            familyMembers.push_back(member);
    }

    void addActivity(Activity* activity)
    {
        if (activity != nullptr)
            activities.push_back(activity);
    }

    void clearObservers()
    {
        familyMembers.clear();
    }

    void clearActivities()
    {
        activities.clear();
    }

    void notifyFamily(const string& activityName,
                      const string& scheduledTime)
    {
        for (FamilyObserver* member : familyMembers)
        {
            if (member != nullptr)
                member->update(activityName, scheduledTime);
        }
    }

    void checkMissedActivities()
    {
        int currentMinutes = convertToMinutes(getCurrentTime());

        if (currentMinutes < 0)
        {
            cout << "Unable to read the current system time.\n";
            return;
        }

        string today = getCurrentDate();
        bool foundMissed = false;

        for (Activity* activity : activities)
        {
            if (activity == nullptr)
                continue;

            if (activity->isCompleted() || activity->isAlerted())
                continue;

            int scheduledMinutes = convertToMinutes(activity->getTime());

            if (scheduledMinutes < 0 || currentMinutes <= scheduledMinutes)
                continue;

            foundMissed = true;

            string activityName = activity->getName();
            string scheduledTime = activity->getTime();

            cout << "\nMISSED ACTIVITY DETECTED\n";
            cout << "Profile ID: " << profileId << '\n';
            cout << "Activity: " << activityName << '\n';
            cout << "Scheduled Time: " << scheduledTime << '\n';

            notifyFamily(activityName, scheduledTime);

            activity->setAlertDate(today);

            WeeklyHistory::recordMissed(
                profileId,
                activityName,
                scheduledTime
            );

            stringstream alert;
            alert << "[" << today << " " << getCurrentTime()
                  << "] Profile " << profileId
                  << ": Missed " << activityName
                  << " scheduled at " << scheduledTime;

            alertHistory.push_back(alert.str());
        }

        if (!foundMissed)
            cout << "\nNo new missed activities found.\n";
    }

    void displayAlertHistory() const
    {
        cout << "\n========== ALERT HISTORY ==========\n";

        if (alertHistory.empty())
        {
            cout << "No alerts recorded.\n";
            return;
        }

        for (size_t i = 0; i < alertHistory.size(); i++)
        {
            cout << i + 1 << ". " << alertHistory[i] << '\n';
        }
    }

    void displayDailyReport() const
    {
        int completed = 0;
        int missed = 0;
        int pending = 0;

        string today = getCurrentDate();

        for (Activity* activity : activities)
        {
            if (activity == nullptr)
                continue;

            if (activity->isCompleted())
                completed++;
            else if (activity->getAlertDate() == today)
                missed++;
            else
                pending++;
        }

        cout << "\n========== DAILY REPORT ==========\n";
        cout << "Profile ID: " << profileId << '\n';
        cout << "Total Activities: " << activities.size() << '\n';
        cout << "Completed: " << completed << '\n';
        cout << "Missed: " << missed << '\n';
        cout << "Pending: " << pending << '\n';
        cout << "Alerts Recorded: " << alertHistory.size() << '\n';
    }

    const vector<string>& getAlertHistory() const
    {
        return alertHistory;
    }

    void loadAlertHistory(const vector<string>& history)
    {
        alertHistory = history;
    }
};

#endif
