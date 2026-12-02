

#ifndef DATA_STORAGE_H
#define DATA_STORAGE_H

#include <iostream>
#include <fstream>
#include <vector>
#include <memory>
#include <string>
#include <sstream>
#include <cstdio>
#include <set>
#include <algorithm>
#include <iomanip>
#include <cctype>

#ifndef NOMINMAX
#define NOMINMAX
#endif

#define byte windows_byte
#include <windows.h>
#undef byte

#include <bcrypt.h>

#include "Activity.h"
#include "MedicationActivity.h"
#include "MealActivity.h"
#include "WalkActivity.h"
#include "CustomActivity.h"
#include "FamilyMember.h"

using namespace std;

struct ElderlyProfile
{
    string id;
    string name;
    int age = 0;

    vector<unique_ptr<Activity>> activities;
    vector<unique_ptr<FamilyMember>> familyMembers;
    vector<string> alertHistory;

    ElderlyProfile() = default;

    ElderlyProfile(const ElderlyProfile&) = delete;
    ElderlyProfile& operator=(const ElderlyProfile&) = delete;

    ElderlyProfile(ElderlyProfile&&) = default;
    ElderlyProfile& operator=(ElderlyProfile&&) = default;
};

class DataStorage
{
private:

    static constexpr ULONG PBKDF2_ITERATIONS = 310000;
    static constexpr ULONG SALT_SIZE = 16;
    static constexpr ULONG HASH_SIZE = 32;

    static string getProfilesFile()
    {
        return "profiles_data.txt";
    }

    static string getTemporaryFile()
    {
        return "profiles_data.tmp";
    }

    static string getCredentialsFile()
    {
        return "login_credentials.txt";
    }

    static string getCredentialsTemporaryFile()
    {
        return "login_credentials.tmp";
    }

    static bool fileExists(const string& filename)
    {
        ifstream file(filename);
        return file.good();
    }

    static bool readLine(ifstream& file, string& value)
    {
        if (!getline(file, value))
            return false;

        if (!value.empty() && value.back() == '\r')
            value.pop_back();

        return true;
    }

    static bool readCount(ifstream& file, int& count)
    {
        string line;

        if (!readLine(file, line))
            return false;

        try
        {
            size_t position = 0;
            count = stoi(line, &position);

            return position == line.size() &&
                   count >= 0 &&
                   count <= 100000;
        }
        catch (...)
        {
            return false;
        }
    }

    static bool validText(const string& value)
    {
        return !value.empty() &&
               value.find('\n') == string::npos &&
               value.find('\r') == string::npos;
    }

    static string lowerText(string value)
    {
        transform(value.begin(), value.end(), value.begin(),
            [](unsigned char c)
            {
                return static_cast<char>(tolower(c));
            });

        return value;
    }

    static string toHex(const unsigned char* data, size_t length)
    {
        stringstream result;
        result << hex << setfill('0');

        for (size_t i = 0; i < length; i++)
        {
            result << setw(2)
                   << static_cast<unsigned int>(data[i]);
        }

        return result.str();
    }

    static bool fromHex(
        const string& hexValue,
        unsigned char* output,
        size_t expectedBytes)
    {
        if (hexValue.size() != expectedBytes * 2)
            return false;

        for (size_t i = 0; i < expectedBytes; i++)
        {
            try
            {
                string part = hexValue.substr(i * 2, 2);
                size_t position = 0;

                unsigned long value = stoul(part, &position, 16);

                if (position != 2 || value > 255)
                    return false;

                output[i] = static_cast<unsigned char>(value);
            }
            catch (...)
            {
                return false;
            }
        }

        return true;
    }

    // Secure PBKDF2-HMAC-SHA256 password hashing.
    static bool generatePasswordHash(
        const string& password,
        string& saltHex,
        string& hashHex)
    {
        unsigned char salt[SALT_SIZE] = {};
        unsigned char hash[HASH_SIZE] = {};

        BCRYPT_ALG_HANDLE algorithmHandle = nullptr;

        NTSTATUS status = BCryptGenRandom(
            nullptr,
            salt,
            SALT_SIZE,
            BCRYPT_USE_SYSTEM_PREFERRED_RNG
        );

        if (status < 0)
        {
            cout << "Unable to generate secure password salt.\n";
            return false;
        }

        status = BCryptOpenAlgorithmProvider(
            &algorithmHandle,
            BCRYPT_SHA256_ALGORITHM,
            nullptr,
            BCRYPT_ALG_HANDLE_HMAC_FLAG
        );

        if (status < 0)
        {
            cout << "Unable to open SHA-256 algorithm provider.\n";
            SecureZeroMemory(salt, SALT_SIZE);
            return false;
        }

        status = BCryptDeriveKeyPBKDF2(
            algorithmHandle,
            reinterpret_cast<PUCHAR>(
                const_cast<char*>(password.data())
            ),
            static_cast<ULONG>(password.size()),
            salt,
            SALT_SIZE,
            PBKDF2_ITERATIONS,
            hash,
            HASH_SIZE,
            0
        );

        BCryptCloseAlgorithmProvider(algorithmHandle, 0);

        if (status < 0)
        {
            cout << "Unable to generate password hash.\n";

            SecureZeroMemory(salt, SALT_SIZE);
            SecureZeroMemory(hash, HASH_SIZE);

            return false;
        }

        saltHex = toHex(salt, SALT_SIZE);
        hashHex = toHex(hash, HASH_SIZE);

        SecureZeroMemory(salt, SALT_SIZE);
        SecureZeroMemory(hash, HASH_SIZE);

        return true;
    }

    static unique_ptr<Activity> createActivity(
        const string& name,
        const string& time)
    {
        if (name == "Medication")
            return make_unique<MedicationActivity>(time);

        if (name == "Meal")
            return make_unique<MealActivity>(time);

        if (name == "Walking")
            return make_unique<WalkActivity>(time);

        return make_unique<CustomActivity>(name, time);
    }

    static bool readProfile(
        ifstream& file,
        ElderlyProfile& profile)
    {
        string line;

        if (!readLine(file, profile.id) ||
            !readLine(file, profile.name) ||
            !readLine(file, line))
            return false;

        try
        {
            profile.age = stoi(line);
        }
        catch (...)
        {
            return false;
        }

        if (profile.id.empty() ||
            profile.name.empty() ||
            profile.age < 0)
            return false;

        int familyCount = 0;

        if (!readCount(file, familyCount))
            return false;

        for (int i = 0; i < familyCount; i++)
        {
            string memberName;
            string phone;

            if (!readLine(file, memberName) ||
                !readLine(file, phone))
                return false;

            if (memberName.empty() || phone.empty())
                return false;

            profile.familyMembers.push_back(
                make_unique<FamilyMember>(memberName, phone)
            );
        }

        int activityCount = 0;

        if (!readCount(file, activityCount))
            return false;

        for (int i = 0; i < activityCount; i++)
        {
            string activityName;
            string scheduledTime;
            string completionDate;
            string alertDate;

            if (!readLine(file, activityName) ||
                !readLine(file, scheduledTime) ||
                !readLine(file, completionDate) ||
                !readLine(file, alertDate))
                return false;

            if (activityName.empty() || scheduledTime.empty())
                return false;

            unique_ptr<Activity> activity =
                createActivity(activityName, scheduledTime);

            activity->setCompletionDate(completionDate);
            activity->setAlertDate(alertDate);

            profile.activities.push_back(move(activity));
        }

        int alertCount = 0;

        if (!readCount(file, alertCount))
            return false;

        for (int i = 0; i < alertCount; i++)
        {
            string alert;

            if (!readLine(file, alert))
                return false;

            profile.alertHistory.push_back(alert);
        }

        return true;
    }

    static bool loadLegacyData(ElderlyProfile& profile)
    {
        ifstream file("elderly_data.txt");

        if (!file)
            return false;

        string header;

        if (!readLine(file, header) ||
            header != "ELDERLY_ROUTINE_MONITOR_V6")
            return false;

        profile.id = "P001";

        string ageText;

        if (!readLine(file, profile.name) ||
            !readLine(file, ageText))
            return false;

        try
        {
            profile.age = stoi(ageText);
        }
        catch (...)
        {
            return false;
        }

        if (profile.name.empty() || profile.age < 0)
            return false;

        int familyCount = 0;

        if (!readCount(file, familyCount))
            return false;

        for (int i = 0; i < familyCount; i++)
        {
            string memberName;
            string phone;

            if (!readLine(file, memberName) ||
                !readLine(file, phone))
                return false;

            profile.familyMembers.push_back(
                make_unique<FamilyMember>(memberName, phone)
            );
        }

        int activityCount = 0;

        if (!readCount(file, activityCount))
            return false;

        for (int i = 0; i < activityCount; i++)
        {
            string activityName;
            string scheduledTime;
            string completionDate;
            string alertDate;

            if (!readLine(file, activityName) ||
                !readLine(file, scheduledTime) ||
                !readLine(file, completionDate) ||
                !readLine(file, alertDate))
                return false;

            unique_ptr<Activity> activity =
                createActivity(activityName, scheduledTime);

            activity->setCompletionDate(completionDate);
            activity->setAlertDate(alertDate);

            profile.activities.push_back(move(activity));
        }

        int historyCount = 0;

        if (!readCount(file, historyCount))
            return false;

        for (int i = 0; i < historyCount; i++)
        {
            string alert;

            if (!readLine(file, alert))
                return false;

            profile.alertHistory.push_back(alert);
        }

        return true;
    }

    static bool replaceFile(
        const string& temporaryFile,
        const string& destinationFile)
    {
        return MoveFileExA(
            temporaryFile.c_str(),
            destinationFile.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH
        ) != 0;
    }

    struct Credential
    {
        string profileId;
        string username;
        string saltHex;
        string hashHex;
    };

    static bool loadCredentials(vector<Credential>& credentials)
    {
        credentials.clear();

        if (!fileExists(getCredentialsFile()))
            return true;

        ifstream file(getCredentialsFile());

        if (!file)
            return false;

        string header;

        if (!readLine(file, header) ||
            header != "ELDERLY_ROUTINE_MONITOR_CREDENTIALS_V1")
            return false;

        int count = 0;

        if (!readCount(file, count))
            return false;

        set<string> usedIds;
        set<string> usedNames;

        for (int i = 0; i < count; i++)
        {
            Credential credential;

            if (!readLine(file, credential.profileId) ||
                !readLine(file, credential.username) ||
                !readLine(file, credential.saltHex) ||
                !readLine(file, credential.hashHex))
            {
                credentials.clear();
                return false;
            }

            if (credential.profileId.empty() ||
                credential.username.empty() ||
                usedIds.count(credential.profileId) ||
                usedNames.count(lowerText(credential.username)))
            {
                credentials.clear();
                return false;
            }

            unsigned char salt[SALT_SIZE];
            unsigned char hash[HASH_SIZE];

            if (!fromHex(credential.saltHex, salt, SALT_SIZE) ||
                !fromHex(credential.hashHex, hash, HASH_SIZE))
            {
                credentials.clear();
                return false;
            }

            usedIds.insert(credential.profileId);
            usedNames.insert(lowerText(credential.username));

            credentials.push_back(credential);
        }

        return true;
    }

    static bool saveCredentials(
        const vector<Credential>& credentials)
    {
        const string temporaryFile = getCredentialsTemporaryFile();

        ofstream file(temporaryFile, ios::trunc);

        if (!file)
        {
            cout << "Unable to create login credentials file.\n";
            return false;
        }

        file << "ELDERLY_ROUTINE_MONITOR_CREDENTIALS_V1\n";
        file << credentials.size() << '\n';

        set<string> usedIds;
        set<string> usedNames;

        for (const Credential& credential : credentials)
        {
            if (!validText(credential.profileId) ||
                !validText(credential.username) ||
                !validText(credential.saltHex) ||
                !validText(credential.hashHex) ||
                usedIds.count(credential.profileId) ||
                usedNames.count(lowerText(credential.username)))
            {
                file.close();
                remove(temporaryFile.c_str());
                return false;
            }

            usedIds.insert(credential.profileId);
            usedNames.insert(lowerText(credential.username));

            file << credential.profileId << '\n';
            file << credential.username << '\n';
            file << credential.saltHex << '\n';
            file << credential.hashHex << '\n';
        }

        file.flush();

        if (!file.good())
        {
            file.close();
            remove(temporaryFile.c_str());
            return false;
        }

        file.close();

        if (!replaceFile(temporaryFile, getCredentialsFile()))
        {
            remove(temporaryFile.c_str());
            cout << "Unable to save login credentials.\n";
            return false;
        }

        return true;
    }

public:

    static bool saveProfiles(
        const vector<ElderlyProfile>& profiles)
    {
        const string temporaryFile = getTemporaryFile();
        const string destinationFile = getProfilesFile();

        ofstream file(temporaryFile, ios::trunc);

        if (!file)
        {
            cout << "Unable to create profile storage file.\n";
            return false;
        }

        file << "ELDERLY_ROUTINE_MONITOR_PROFILES_V1\n";
        file << profiles.size() << '\n';

        set<string> usedIds;

        for (const ElderlyProfile& profile : profiles)
        {
            if (profile.id.empty() ||
                profile.name.empty() ||
                profile.age < 0 ||
                !validText(profile.id) ||
                !validText(profile.name) ||
                usedIds.count(profile.id) > 0)
            {
                file.close();
                remove(temporaryFile.c_str());

                cout << "Invalid or duplicate profile details.\n";
                return false;
            }

            usedIds.insert(profile.id);

            file << profile.id << '\n';
            file << profile.name << '\n';
            file << profile.age << '\n';

            file << profile.familyMembers.size() << '\n';

            for (const auto& member : profile.familyMembers)
            {
                if (!member ||
                    !validText(member->getName()) ||
                    !validText(member->getPhone()))
                {
                    file.close();
                    remove(temporaryFile.c_str());

                    cout << "Invalid family member details.\n";
                    return false;
                }

                file << member->getName() << '\n';
                file << member->getPhone() << '\n';
            }

            file << profile.activities.size() << '\n';

            for (const auto& activity : profile.activities)
            {
                // Activity name and time are mandatory.
                // Completion and alert dates are allowed to be empty.
                if (!activity ||
                    !validText(activity->getName()) ||
                    !validText(activity->getTime()) ||
                    activity->getCompletionDate().find('\n') != string::npos ||
                    activity->getCompletionDate().find('\r') != string::npos ||
                    activity->getAlertDate().find('\n') != string::npos ||
                    activity->getAlertDate().find('\r') != string::npos)
                {
                    file.close();
                    remove(temporaryFile.c_str());

                    cout << "Invalid activity details.\n";
                    return false;
                }

                file << activity->getName() << '\n';
                file << activity->getTime() << '\n';
                file << activity->getCompletionDate() << '\n';
                file << activity->getAlertDate() << '\n';
            }

            file << profile.alertHistory.size() << '\n';

            for (const string& alert : profile.alertHistory)
            {
                if (alert.find('\n') != string::npos ||
                    alert.find('\r') != string::npos)
                {
                    file.close();
                    remove(temporaryFile.c_str());

                    cout << "Invalid alert history details.\n";
                    return false;
                }

                file << alert << '\n';
            }
        }

        file.flush();

        if (!file.good())
        {
            file.close();
            remove(temporaryFile.c_str());

            cout << "Error writing profile data.\n";
            return false;
        }

        file.close();

        if (!replaceFile(temporaryFile, destinationFile))
        {
            remove(temporaryFile.c_str());

            cout << "Unable to update profile storage file.\n";
            cout << "Windows error code: " << GetLastError() << '\n';

            return false;
        }

        return true;
    }

    static bool loadProfiles(vector<ElderlyProfile>& profiles)
    {
        profiles.clear();

        const string profilesFile = getProfilesFile();

        if (fileExists(profilesFile))
        {
            ifstream file(profilesFile);

            if (!file)
                return false;

            string header;

            if (!readLine(file, header) ||
                header != "ELDERLY_ROUTINE_MONITOR_PROFILES_V1")
            {
                cout << "Invalid profile storage format.\n";
                return false;
            }

            int profileCount = 0;

            if (!readCount(file, profileCount))
                return false;

            set<string> usedIds;

            for (int i = 0; i < profileCount; i++)
            {
                ElderlyProfile profile;

                if (!readProfile(file, profile))
                {
                    profiles.clear();
                    cout << "Unable to read saved profile data.\n";
                    return false;
                }

                if (usedIds.count(profile.id) > 0)
                {
                    profiles.clear();
                    cout << "Duplicate profile ID found.\n";
                    return false;
                }

                usedIds.insert(profile.id);
                profiles.push_back(move(profile));
            }

            return true;
        }

        if (fileExists("elderly_data.txt"))
        {
            ElderlyProfile oldProfile;

            if (!loadLegacyData(oldProfile))
            {
                cout << "Unable to migrate the old profile data.\n";
                return false;
            }

            profiles.push_back(move(oldProfile));

            if (!saveProfiles(profiles))
            {
                profiles.clear();
                return false;
            }

            cout << "Old profile successfully migrated to P001.\n";
            cout << "Original elderly_data.txt has been preserved.\n";

            return true;
        }

        return false;
    }

    // Check whether a profile already has a website password.
    static bool hasPassword(const string& profileId)
    {
        vector<Credential> credentials;

        if (!loadCredentials(credentials))
            return false;

        for (const Credential& credential : credentials)
        {
            if (credential.profileId == profileId)
                return true;
        }

        return false;
    }

    // Save a secure password for an elderly profile.
    static bool savePassword(
        const ElderlyProfile& profile,
        const string& password)
    {
        if (profile.id.empty() ||
            profile.name.empty() ||
            password.size() < 8 ||
            !validText(profile.id) ||
            !validText(profile.name))
        {
            cout << "Invalid profile or password. Password must contain at least 8 characters.\n";
            return false;
        }

        vector<Credential> credentials;

        if (!loadCredentials(credentials))
        {
            cout << "Unable to read existing login credentials.\n";
            return false;
        }

        const string usernameKey = lowerText(profile.name);

        for (const Credential& credential : credentials)
        {
            if (credential.profileId == profile.id)
            {
                cout << "This profile already has a password.\n";
                return false;
            }

            if (lowerText(credential.username) == usernameKey)
            {
                cout << "This username is already assigned to another profile.\n";
                return false;
            }
        }

        string saltHex;
        string hashHex;

        if (!generatePasswordHash(password, saltHex, hashHex))
            return false;

        Credential credential;

        credential.profileId = profile.id;
        credential.username = profile.name;
        credential.saltHex = saltHex;
        credential.hashHex = hashHex;

        credentials.push_back(credential);

        return saveCredentials(credentials);
    }

    static string generateNextId(
        const vector<ElderlyProfile>& profiles)
    {
        int highestNumber = 0;

        for (const ElderlyProfile& profile : profiles)
        {
            if (profile.id.size() < 2 ||
                profile.id[0] != 'P')
                continue;

            try
            {
                int number = stoi(profile.id.substr(1));
                highestNumber = max(highestNumber, number);
            }
            catch (...)
            {
                // Ignore IDs that do not follow the P-number format.
            }
        }

        stringstream result;
        result << 'P' << (highestNumber + 1);

        return result.str();
    }

    static ElderlyProfile* findProfile(
        vector<ElderlyProfile>& profiles,
        const string& id)
    {
        for (ElderlyProfile& profile : profiles)
        {
            if (profile.id == id)
                return &profile;
        }

        return nullptr;
    }
};

#endif
