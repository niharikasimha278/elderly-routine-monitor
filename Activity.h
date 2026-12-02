

#ifndef ACTIVITY_H
#define ACTIVITY_H

#include <iostream>
#include <string>
#include <ctime>
#include <iomanip>
#include <sstream>

using namespace std;

class Activity
{
protected:
    string activityName;
    string scheduledTime;
    string completionDate;
    string alertDate;

public:

    Activity(string name, string time)
    {
        activityName = name;
        scheduledTime = time;
        completionDate = "";
        alertDate = "";
    }

    static string getTodayDate()
    {
        time_t now = time(nullptr);
        tm* current = localtime(&now);

        ostringstream date;
        date << put_time(current, "%Y-%m-%d");

        return date.str();
    }

    static bool isValidTime(string time)
    {
        int hour, minute;
        char colon;
        string period;

        istringstream input(time);

        if (!(input >> hour >> colon >> minute >> period))
            return false;

        input >> ws;

        if (!input.eof())
            return false;

        if (colon != ':')
            return false;

        if (hour < 1 || hour > 12)
            return false;

        if (minute < 0 || minute > 59)
            return false;

        if (period != "AM" && period != "PM")
            return false;

        return true;
    }

    virtual void display()
    {
        cout << activityName
             << " - Scheduled at: "
             << scheduledTime << endl;
    }

    void markCompleted()
    {
        completionDate = getTodayDate();

        cout << activityName
             << " marked as completed for today!" << endl;
    }

    string getName()
    {
        return activityName;
    }

    string getTime()
    {
        return scheduledTime;
    }

    bool isCompleted()
    {
        return completionDate == getTodayDate();
    }

    void setCompleted(bool status)
    {
        completionDate = status ? getTodayDate() : "";
    }

    bool isAlerted()
    {
        return alertDate == getTodayDate();
    }

    void setAlerted(bool status)
    {
        alertDate = status ? getTodayDate() : "";
    }

    string getCompletionDate()
    {
        return completionDate;
    }

    string getAlertDate()
    {
        return alertDate;
    }

    void setCompletionDate(string date)
    {
        completionDate = date;
    }

    void setAlertDate(string date)
    {
        alertDate = date;
    }

    virtual ~Activity() {}
};

#endif
