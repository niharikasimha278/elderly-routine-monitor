

#include <iostream>
#include <vector>
#include <memory>
#include <limits>
#include <string>
#include <cstdlib>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <conio.h>

#include "MedicationActivity.h"
#include "MealActivity.h"
#include "WalkActivity.h"
#include "CustomActivity.h"
#include "FamilyMember.h"
#include "RoutineMonitor.h"
#include "DataStorage.h"
#include "WeeklyHistory.h"

using namespace std;

int readNumber(const string& message)
{
    int number;

    while (true)
    {
        cout << message;

        if (cin >> number)
            return number;

        cout << "Invalid input! Enter numbers only.\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
    }
}

string readPassword(const string& message)
{
    string password;
    char character;

    cout << message;

    while (true)
    {
        character = _getch();

        if (character == '\r' || character == '\n')
        {
            cout << '\n';
            break;
        }

        if (character == '\b')
        {
            if (!password.empty())
            {
                password.pop_back();
                cout << "\b \b";
            }
        }
        else if (character >= 32 && character <= 126)
        {
            password += character;
            cout << '*';
        }
    }

    return password;
}

bool createPasswordForProfile(const ElderlyProfile& profile)
{
    cout << "\n========== WEBSITE PASSWORD SETUP ==========\n";
    cout << "Username: " << profile.name << '\n';
    cout << "Profile ID: " << profile.id << '\n';

    while (true)
    {
        string password = readPassword(
            "Create password (minimum 8 characters): ");

        if (password.length() < 8)
        {
            cout << "Password must contain at least 8 characters.\n";
            continue;
        }

        string confirmation = readPassword("Confirm password: ");

        if (password != confirmation)
        {
            cout << "Passwords do not match. Try again.\n";
            continue;
        }

        if (DataStorage::savePassword(profile, password))
        {
            cout << "\nPassword created successfully!\n";
            cout << "Website username: " << profile.name << '\n';
            return true;
        }

        cout << "\nPassword could not be saved.\n";
        return false;
    }
}

bool setupPasswordsForExistingProfiles(
    const vector<ElderlyProfile>& profiles)
{
    cout << "\n========================================\n";
    cout << "       WEBSITE LOGIN SETUP\n";
    cout << "========================================\n";

    bool pendingPassword = false;

    for (const ElderlyProfile& profile : profiles)
    {
        if (!DataStorage::hasPassword(profile.id))
        {
            pendingPassword = true;

            cout << "\nA website password is required for "
                 << profile.name << ".\n";

            if (!createPasswordForProfile(profile))
                return false;
        }
    }

    if (!pendingPassword)
        cout << "\nAll registered profiles already have website passwords.\n";
    else
        cout << "\nPassword setup completed for existing profiles.\n";

    return true;
}

void configureMonitor(
    RoutineMonitor& monitor,
    ElderlyProfile& profile)
{
    monitor.clearActivities();
    monitor.clearObservers();

    monitor.setProfileId(profile.id);

    for (auto& activity : profile.activities)
        monitor.addActivity(activity.get());

    for (auto& member : profile.familyMembers)
        monitor.addObserver(member.get());

    monitor.loadAlertHistory(profile.alertHistory);
}

bool saveAllProfiles(
    vector<ElderlyProfile>& profiles,
    RoutineMonitor& monitor,
    ElderlyProfile& activeProfile)
{
    activeProfile.alertHistory = monitor.getAlertHistory();

    if (!WeeklyHistory::syncSchedule(
            activeProfile.id,
            activeProfile.activities))
    {
        cout << "\nWarning: Weekly history could not be updated.\n";
    }

    return DataStorage::saveProfiles(profiles);
}

void displayProfiles(const vector<ElderlyProfile>& profiles)
{
    cout << "\n========== REGISTERED ELDERLY PROFILES ==========\n";

    if (profiles.empty())
    {
        cout << "No profiles registered.\n";
        return;
    }

    for (size_t i = 0; i < profiles.size(); i++)
    {
        cout << "\n" << i + 1 << ". Profile ID: "
             << profiles[i].id << '\n';

        cout << "   Name: " << profiles[i].name << '\n';
        cout << "   Age: " << profiles[i].age << '\n';

        cout << "   Activities: "
             << profiles[i].activities.size() << '\n';

        cout << "   Family Members: "
             << profiles[i].familyMembers.size() << '\n';
    }
}

size_t chooseProfile(const vector<ElderlyProfile>& profiles)
{
    displayProfiles(profiles);

    while (true)
    {
        int selected = readNumber(
            "\nEnter the profile number you want to open: ");

        if (selected >= 1 &&
            selected <= static_cast<int>(profiles.size()))
        {
            return static_cast<size_t>(selected - 1);
        }

        cout << "Invalid profile number! Please choose again.\n";
    }
}

bool registerNewProfile(
    vector<ElderlyProfile>& profiles,
    bool clearPendingInput = true)
{
    ElderlyProfile profile;

    cout << "\n========== REGISTER NEW ELDERLY PERSON ==========\n";

    if (clearPendingInput)
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

    cout << "Enter elderly person's name: ";
    getline(cin, profile.name);

    if (profile.name.empty() ||
        profile.name.find_first_of("|\r\n") != string::npos)
    {
        cout << "Invalid name!\n";
        return false;
    }

    string newName = profile.name;

    transform(
        newName.begin(),
        newName.end(),
        newName.begin(),
        [](unsigned char c)
        {
            return static_cast<char>(tolower(c));
        }
    );

    for (const ElderlyProfile& existing : profiles)
    {
        string existingName = existing.name;

        transform(
            existingName.begin(),
            existingName.end(),
            existingName.begin(),
            [](unsigned char c)
            {
                return static_cast<char>(tolower(c));
            }
        );

        if (newName == existingName)
        {
            cout << "This elderly person's name is already registered.\n";
            return false;
        }
    }

    do
    {
        profile.age = readNumber("Enter age: ");

        if (profile.age < 1 || profile.age > 120)
            cout << "Enter a valid age between 1 and 120.\n";

    } while (profile.age < 1 || profile.age > 120);

    // Recovery for Seetha's already-created website credentials.
    bool recoveringSeetha =
        (newName == "seetha" && DataStorage::hasPassword("P4"));

    if (recoveringSeetha)
    {
        for (const ElderlyProfile& existing : profiles)
        {
            if (existing.id == "P4")
            {
                cout << "\nProfile ID P4 is already assigned to another profile.\n";
                cout << "Recovery cancelled to protect existing data.\n";
                return false;
            }
        }

        profile.id = "P4";

        cout << "\nExisting website credentials found for Seetha.\n";
        cout << "Reusing Profile ID: P4\n";
        cout << "Your existing website password will remain unchanged.\n";
    }
    else
    {
        profile.id = DataStorage::generateNextId(profiles);

        if (!createPasswordForProfile(profile))
        {
            cout << "Profile registration cancelled.\n";
            return false;
        }
    }

    profiles.push_back(move(profile));

    cout << "\nRegistration successful!\n";
    cout << "Assigned Profile ID: " << profiles.back().id << '\n';
    cout << "Website Username: " << profiles.back().name << '\n';

    if (recoveringSeetha)
        cout << "Existing website password reused successfully.\n";
    else
        cout << "Website password has been saved securely.\n";

    return true;
}

int main()
{
    vector<ElderlyProfile> profiles;
    RoutineMonitor monitor;

    size_t activeIndex = 0;

    cout << "\n========================================\n";
    cout << "       ELDERLY ROUTINE MONITOR\n";
    cout << "========================================\n";

    bool dataLoaded = DataStorage::loadProfiles(profiles);

    if (!dataLoaded)
    {
        ifstream databaseFile("profiles_data.txt");
        ifstream legacyFile("elderly_data.txt");

        if (databaseFile.good() || legacyFile.good())
        {
            cout << "\nUnable to load existing saved data safely."
                 << "\nYour existing files have not been intentionally overwritten."
                 << "\nPlease resolve the storage issue before continuing.\n";

            return 1;
        }

        cout << "\nNo previous profile found."
             << "\nLet's register the first elderly person.\n";

        if (!registerNewProfile(profiles, false))
            return 1;

        if (!DataStorage::saveProfiles(profiles))
        {
            cout << "\nUnable to save the first profile.\n";
            return 1;
        }
    }
    else
    {
        cout << "\nProfiles loaded successfully!\n";
        cout << "Total registered profiles: "
             << profiles.size() << '\n';
    }

    if (profiles.empty())
    {
        cout << "\nNo elderly profiles available.\n";
        return 1;
    }

    if (!setupPasswordsForExistingProfiles(profiles))
        return 1;

    activeIndex = profiles.size();

    int choice = 0;

    do
    {
        bool profileOpen = activeIndex < profiles.size();

        cout << "\n========================================\n";
        cout << "              MAIN MENU\n";
        cout << "========================================\n";

        if (profileOpen)
        {
            cout << "Active Profile: "
                 << profiles[activeIndex].name
                 << " (" << profiles[activeIndex].id << ")\n";
        }
        else
        {
            cout << "No profile currently open.\n";
        }

        cout << "----------------------------------------\n";
        cout << "1. Add Daily Activity\n";
        cout << "2. Register Family Member\n";
        cout << "3. View Daily Activities\n";
        cout << "4. Mark Activity Completed\n";
        cout << "5. Check Missed Activities\n";
        cout << "6. View Family Members\n";
        cout << "7. View Elderly Person Details\n";
        cout << "8. View Missed Activity History\n";
        cout << "9. View Daily Report\n";
        cout << "10. Save Data\n";
        cout << "11. Open Weekly Dashboard\n";
        cout << "12. Manage Elderly Profiles\n";
        cout << "13. Exit\n";

        choice = readNumber("\nEnter your choice: ");

        if (choice < 1 || choice > 13)
        {
            cout << "\nInvalid choice! Please try again.\n";
            continue;
        }

        if (choice >= 1 && choice <= 11 &&
            activeIndex >= profiles.size())
        {
            cout << "\nNo profile is currently open.\n";
            cout << "Select an elderly profile to continue.\n";

            activeIndex = chooseProfile(profiles);

            configureMonitor(monitor, profiles[activeIndex]);

            WeeklyHistory::syncSchedule(
                profiles[activeIndex].id,
                profiles[activeIndex].activities
            );

            cout << "\nProfile opened successfully: "
                 << profiles[activeIndex].name << '\n';
        }

        if (choice >= 1 && choice <= 11)
        {
            ElderlyProfile& activeProfile = profiles[activeIndex];

            if (choice == 1)
            {
                int type;
                string time;
                string customName;

                cout << "\n--- ADD DAILY ACTIVITY ---\n";
                cout << "1. Medication\n";
                cout << "2. Meal\n";
                cout << "3. Walking\n";
                cout << "4. Custom Activity\n";

                type = readNumber("Select activity type: ");

                if (type < 1 || type > 4)
                {
                    cout << "Invalid activity type!\n";
                    continue;
                }

                cin.ignore(numeric_limits<streamsize>::max(), '\n');

                if (type == 4)
                {
                    cout << "Enter custom activity name: ";
                    getline(cin, customName);

                    if (customName.empty() ||
                        customName.find_first_of("|\r\n") != string::npos)
                    {
                        cout << "Invalid activity name!\n";
                        continue;
                    }
                }

                cout << "Enter scheduled time (example 08:00 AM): ";
                getline(cin, time);

                if (!Activity::isValidTime(time))
                {
                    cout << "Invalid time! Use format like 08:00 AM.\n";
                    continue;
                }

                if (type == 1)
                    activeProfile.activities.push_back(
                        make_unique<MedicationActivity>(time));
                else if (type == 2)
                    activeProfile.activities.push_back(
                        make_unique<MealActivity>(time));
                else if (type == 3)
                    activeProfile.activities.push_back(
                        make_unique<WalkActivity>(time));
                else
                    activeProfile.activities.push_back(
                        make_unique<CustomActivity>(customName, time));

                monitor.addActivity(activeProfile.activities.back().get());

                WeeklyHistory::syncSchedule(
                    activeProfile.id,
                    activeProfile.activities
                );

                cout << "\nActivity added successfully!\n";

                if (!saveAllProfiles(profiles, monitor, activeProfile))
                    cout << "Warning: Profile data could not be saved.\n";
            }

            else if (choice == 2)
            {
                string name;
                string phone;

                cin.ignore(numeric_limits<streamsize>::max(), '\n');

                cout << "\nEnter family member name: ";
                getline(cin, name);

                if (name.empty() ||
                    name.find_first_of("|\r\n") != string::npos)
                {
                    cout << "Invalid name!\n";
                    continue;
                }

                cout << "Enter phone number: ";
                getline(cin, phone);

                if (!FamilyMember::isValidPhone(phone))
                {
                    cout << "Invalid phone number! Enter 10 to 15 digits.\n";
                    continue;
                }

                activeProfile.familyMembers.push_back(
                    make_unique<FamilyMember>(name, phone));

                monitor.addObserver(activeProfile.familyMembers.back().get());

                cout << "\nFamily member registered successfully!\n";

                if (!saveAllProfiles(profiles, monitor, activeProfile))
                    cout << "Warning: Profile data could not be saved.\n";
            }

            else if (choice == 3)
            {
                cout << "\n========== DAILY ACTIVITIES ==========\n";

                if (activeProfile.activities.empty())
                    cout << "No activities added yet.\n";

                for (size_t i = 0;
                     i < activeProfile.activities.size(); i++)
                {
                    Activity* activity =
                        activeProfile.activities[i].get();

                    cout << "\n" << i + 1 << ". ";
                    activity->display();

                    string status;

                    if (activity->isCompleted())
                        status = "Completed";
                    else if (activity->getAlertDate() ==
                             WeeklyHistory::getTodayDate())
                        status = "Missed";
                    else
                        status = "Pending";

                    cout << "Status: " << status << '\n';
                }
            }

            else if (choice == 4)
            {
                if (activeProfile.activities.empty())
                {
                    cout << "No activities available.\n";
                    continue;
                }

                cout << "\n--- MARK ACTIVITY COMPLETED ---\n";

                for (size_t i = 0;
                     i < activeProfile.activities.size(); i++)
                {
                    Activity* activity =
                        activeProfile.activities[i].get();

                    string status;

                    if (activity->isCompleted())
                        status = "Completed";
                    else if (activity->getAlertDate() ==
                             WeeklyHistory::getTodayDate())
                        status = "Missed";
                    else
                        status = "Pending";

                    cout << i + 1 << ". "
                         << activity->getName()
                         << " - " << status << '\n';
                }

                int number = readNumber("Enter activity number: ");

                if (number >= 1 &&
                    number <= static_cast<int>(activeProfile.activities.size()))
                {
                    Activity* selected =
                        activeProfile.activities[number - 1].get();

                    if (selected->isCompleted())
                    {
                        cout << "This activity is already completed today.\n";
                        continue;
                    }

                    selected->markCompleted();

                    WeeklyHistory::recordCompletion(
                        activeProfile.id,
                        selected->getName(),
                        selected->getTime()
                    );

                    cout << "\nActivity marked as completed!\n";

                    if (!saveAllProfiles(profiles, monitor, activeProfile))
                        cout << "Warning: Profile data could not be saved.\n";
                }
                else
                {
                    cout << "Invalid activity number!\n";
                }
            }

            else if (choice == 5)
            {
                cout << "\n========== MISSED ACTIVITY CHECK ==========\n";

                monitor.checkMissedActivities();

                if (!saveAllProfiles(profiles, monitor, activeProfile))
                    cout << "Warning: Profile data could not be saved.\n";
            }

            else if (choice == 6)
            {
                cout << "\n========== FAMILY MEMBERS ==========\n";

                if (activeProfile.familyMembers.empty())
                    cout << "No family members registered.\n";

                for (size_t i = 0;
                     i < activeProfile.familyMembers.size(); i++)
                {
                    cout << "\nMember " << i + 1 << '\n';

                    cout << "Name: "
                         << activeProfile.familyMembers[i]->getName()
                         << '\n';

                    cout << "Phone: "
                         << activeProfile.familyMembers[i]->getPhone()
                         << '\n';
                }
            }

            else if (choice == 7)
            {
                cout << "\n========== ELDERLY PERSON DETAILS ==========\n";

                cout << "Profile ID: " << activeProfile.id << '\n';
                cout << "Name: " << activeProfile.name << '\n';
                cout << "Age: " << activeProfile.age << '\n';

                cout << "Total Activities: "
                     << activeProfile.activities.size() << '\n';

                cout << "Family Members: "
                     << activeProfile.familyMembers.size() << '\n';
            }

            else if (choice == 8)
            {
                monitor.displayAlertHistory();
            }

            else if (choice == 9)
            {
                monitor.displayDailyReport();
            }

            else if (choice == 10)
            {
                if (saveAllProfiles(profiles, monitor, activeProfile))
                    cout << "\nAll profiles saved successfully!\n";
                else
                    cout << "\nUnable to save profile data.\n";
            }

            else if (choice == 11)
            {
                saveAllProfiles(profiles, monitor, activeProfile);

                cout << "\nOpening Weekly Dashboard...\n";

                string command =
                    ".\\dashboard.exe " + activeProfile.id;

                int result = system(command.c_str());

                if (result != 0)
                {
                    cout << "\nDashboard could not be opened."
                         << "\nCheck whether dashboard.exe has been built.\n";
                }
            }
        }

        else if (choice == 12)
        {
            if (activeIndex < profiles.size())
            {
                if (!saveAllProfiles(
                        profiles,
                        monitor,
                        profiles[activeIndex]))
                {
                    cout << "\nWarning: Current profile could not be saved.\n";
                }
            }

            cout << "\n========== PROFILE MANAGEMENT ==========\n";
            cout << "1. Register New Elderly Person\n";
            cout << "2. View All Profiles\n";
            cout << "3. Open / Switch Profile\n";
            cout << "4. Close Active Profile\n";
            cout << "5. Return to Main Menu\n";

            int profileChoice = readNumber("\nEnter your choice: ");

            if (profileChoice == 1)
            {
                if (registerNewProfile(profiles))
                {
                    if (DataStorage::saveProfiles(profiles))
                    {
                        cout << "\nNew profile saved successfully.\n";
                        cout << "The new profile is registered but not opened.\n";
                        cout << "Use option 3 to open it when required.\n";
                    }
                    else
                    {
                        cout << "\nProfile could not be saved.\n";
                        profiles.pop_back();
                    }
                }
            }

            else if (profileChoice == 2)
            {
                displayProfiles(profiles);
            }

            else if (profileChoice == 3)
            {
                if (profiles.empty())
                {
                    cout << "\nNo profiles available.\n";
                }
                else
                {
                    cout << "\nChoose the profile you want to open.\n";

                    activeIndex = chooseProfile(profiles);

                    configureMonitor(
                        monitor,
                        profiles[activeIndex]
                    );

                    WeeklyHistory::syncSchedule(
                        profiles[activeIndex].id,
                        profiles[activeIndex].activities
                    );

                    cout << "\nProfile opened successfully: "
                         << profiles[activeIndex].name << '\n';
                }
            }

            else if (profileChoice == 4)
            {
                if (activeIndex < profiles.size())
                {
                    activeIndex = profiles.size();

                    monitor.clearActivities();
                    monitor.clearObservers();

                    cout << "\nActive profile closed successfully.\n";
                }
                else
                {
                    cout << "\nNo profile is currently open.\n";
                }
            }

            else if (profileChoice != 5)
            {
                cout << "Invalid profile management choice!\n";
            }
        }

        else if (choice == 13)
        {
            if (activeIndex < profiles.size())
            {
                if (saveAllProfiles(
                        profiles,
                        monitor,
                        profiles[activeIndex]))
                {
                    cout << "\nAll profiles saved successfully!\n";
                }
                else
                {
                    cout << "\nWarning: Some profile data could not be saved.\n";
                }
            }
            else
            {
                DataStorage::saveProfiles(profiles);
                cout << "\nProfile data saved.\n";
            }

            cout << "\nThank you for using Elderly Routine Monitor!\n";
        }

    } while (choice != 13);

    return 0;
}
