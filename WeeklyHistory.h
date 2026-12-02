

#ifndef WEEKLY_HISTORY_H
#define WEEKLY_HISTORY_H

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <memory>
#include <cctype>
#include <cstdio>

#include "Activity.h"

using namespace std;

struct DailyStat
{
    string date;
    string dayName;

    int scheduled = 0;
    int completed = 0;
    int missed = 0;
};

class WeeklyHistory
{
private:

    static bool validProfileId(const string& profileId)
    {
        if (profileId.size() < 2 || profileId[0] != 'P')
            return false;

        for (size_t i = 1; i < profileId.size(); i++)
        {
            if (!isdigit(static_cast<unsigned char>(profileId[i])))
                return false;
        }

        return true;
    }

    static string getFileName(const string& profileId)
    {
        return "weekly_history_" + profileId + ".txt";
    }

    static string getScheduleFileName(const string& profileId)
    {
        return "weekly_schedule_" + profileId + ".txt";
    }

    static bool migrateLegacyHistory(const string& profileId)
    {
        if (!validProfileId(profileId))
            return false;

        string destination = getFileName(profileId);

        ifstream existing(destination);

        if (existing.good())
            return true;

        existing.close();

        if (profileId != "P001")
            return true;

        ifstream oldFile("weekly_history.txt", ios::binary);

        if (!oldFile)
            return true;

        ofstream newFile(destination, ios::binary);

        if (!newFile)
            return false;

        newFile << oldFile.rdbuf();

        bool success = newFile.good();

        oldFile.close();
        newFile.close();

        return success;
    }

    static bool recordExists(
        const string& profileId,
        const string& type,
        const string& date,
        const string& activityName)
    {
        if (!validProfileId(profileId))
            return false;

        ifstream file(getFileName(profileId));

        if (!file)
            return false;

        string line;
        string expected = type + "|" + date + "|" + activityName;

        while (getline(file, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();

            if (line == expected)
                return true;
        }

        return false;
    }

    static bool saveRecord(
        const string& profileId,
        const string& type,
        const string& date,
        const string& activityName)
    {
        if (!validProfileId(profileId) ||
            (type != "S" && type != "C" && type != "M") ||
            activityName.empty() ||
            activityName.find('|') != string::npos ||
            activityName.find('\n') != string::npos ||
            activityName.find('\r') != string::npos)
        {
            return false;
        }

        if (!migrateLegacyHistory(profileId))
            return false;

        if (recordExists(profileId, type, date, activityName))
            return true;

        ofstream file(getFileName(profileId), ios::app);

        if (!file)
            return false;

        file << type << "|" << date << "|" << activityName << '\n';

        return file.good();
    }

    static string formatDate(time_t timestamp)
    {
        tm* localTime = localtime(&timestamp);

        if (localTime == nullptr)
            return "";

        stringstream result;
        result << put_time(localTime, "%Y-%m-%d");

        return result.str();
    }

    static string formatDay(time_t timestamp)
    {
        tm* localTime = localtime(&timestamp);

        if (localTime == nullptr)
            return "";

        stringstream result;
        result << put_time(localTime, "%a");

        return result.str();
    }

    static vector<string> loadWeeklySchedule(
        const string& profileId)
    {
        vector<string> schedule;

        if (!validProfileId(profileId))
            return schedule;

        ifstream file(getScheduleFileName(profileId));

        if (!file)
            return schedule;

        string activityName;

        while (getline(file, activityName))
        {
            if (!activityName.empty() &&
                activityName.back() == '\r')
            {
                activityName.pop_back();
            }

            if (!activityName.empty())
                schedule.push_back(activityName);
        }

        return schedule;
    }

    static bool saveWeeklySchedule(
        const string& profileId,
        const vector<string>& schedule)
    {
        if (!validProfileId(profileId))
            return false;

        string fileName = getScheduleFileName(profileId);
        string tempName = fileName + ".tmp";

        ofstream file(tempName, ios::trunc);

        if (!file)
            return false;

        for (const string& activityName : schedule)
        {
            if (activityName.empty() ||
                activityName.find_first_of("|\r\n") != string::npos)
            {
                file.close();
                remove(tempName.c_str());
                return false;
            }

            file << activityName << '\n';
        }

        if (!file.good())
        {
            file.close();
            remove(tempName.c_str());
            return false;
        }

        file.close();

        if (remove(fileName.c_str()) != 0)
        {
            ifstream existing(fileName);

            if (existing.good())
            {
                existing.close();
                remove(tempName.c_str());
                return false;
            }
        }

        if (rename(tempName.c_str(), fileName.c_str()) != 0)
        {
            remove(tempName.c_str());
            return false;
        }

        return true;
    }

    static vector<DailyStat> createLastSevenDays()
    {
        vector<DailyStat> weeklyData;

        time_t now = time(nullptr);

        tm today = *localtime(&now);

        today.tm_hour = 12;
        today.tm_min = 0;
        today.tm_sec = 0;

        for (int i = 6; i >= 0; i--)
        {
            tm day = today;
            day.tm_mday -= i;

            time_t dayTimestamp = mktime(&day);

            DailyStat stat;
            stat.date = formatDate(dayTimestamp);
            stat.dayName = formatDay(dayTimestamp);

            weeklyData.push_back(stat);
        }

        return weeklyData;
    }

public:

    static string getTodayDate()
    {
        return formatDate(time(nullptr));
    }

    // Save the permanent routine for this profile.
    // The same schedule applies every day of the week.

    static bool syncSchedule(
        const string& profileId,
        vector<unique_ptr<Activity>>& activities)
    {
        if (!validProfileId(profileId))
            return false;

        if (!migrateLegacyHistory(profileId))
            return false;

        vector<string> schedule;

        for (const auto& activity : activities)
        {
            if (!activity)
                continue;

            string name = activity->getName();

            if (name.empty() ||
                name.find_first_of("|\r\n") != string::npos)
            {
                return false;
            }

            schedule.push_back(name);
        }

        if (!saveWeeklySchedule(profileId, schedule))
            return false;

        return true;
    }

    static bool recordCompletion(
        const string& profileId,
        const string& activityName,
        const string& time)
    {
        (void)time;

        return saveRecord(
            profileId,
            "C",
            getTodayDate(),
            activityName
        );
    }

    static bool recordMissed(
        const string& profileId,
        const string& activityName,
        const string& time)
    {
        (void)time;

        return saveRecord(
            profileId,
            "M",
            getTodayDate(),
            activityName
        );
    }

    static vector<DailyStat> getLastSevenDays(
        const string& profileId)
    {
        vector<DailyStat> weeklyData;

        if (!validProfileId(profileId))
            return weeklyData;

        if (!migrateLegacyHistory(profileId))
            return weeklyData;

        weeklyData = createLastSevenDays();

        // Apply the permanent weekly schedule to all seven days.

        vector<string> schedule = loadWeeklySchedule(profileId);

        if (!schedule.empty())
        {
            for (DailyStat& day : weeklyData)
                day.scheduled = static_cast<int>(schedule.size());
        }

        // Read the individual daily completion and missed records.

        ifstream file(getFileName(profileId));

        if (!file)
            return weeklyData;

        string line;

        while (getline(file, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();

            stringstream parser(line);

            string type;
            string date;
            string activityName;

            if (!getline(parser, type, '|') ||
                !getline(parser, date, '|') ||
                !getline(parser, activityName))
            {
                continue;
            }

            for (DailyStat& stat : weeklyData)
            {
                if (stat.date != date)
                    continue;

                // Old scheduled records are used only when
                // no permanent schedule file exists.

                if (schedule.empty() && type == "S")
                    stat.scheduled++;

                else if (type == "C")
                    stat.completed++;

                else if (type == "M")
                    stat.missed++;

                break;
            }
        }

        return weeklyData;
    }
};

#endif
