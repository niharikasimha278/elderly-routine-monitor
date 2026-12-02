

#ifndef FAMILY_MEMBER_H
#define FAMILY_MEMBER_H

#include "FamilyObserver.h"

#include <iostream>
#include <string>
#include <cctype>

using namespace std;

class FamilyMember : public FamilyObserver
{
private:
    string memberName;
    string phoneNumber;

public:

    FamilyMember(string name, string phone)
    {
        memberName = name;
        phoneNumber = phone;
    }

    void update(string activityName, string scheduledTime) override
    {
        cout << "\n========== FAMILY ALERT ==========\n";

        cout << "Alert To: " << memberName << endl;
        cout << "Phone: " << phoneNumber << endl;
        cout << "Missed Activity: " << activityName << endl;
        cout << "Scheduled Time: " << scheduledTime << endl;

        cout << "Please check on the elderly person!\n";
        cout << "==================================\n";
    }

    string getName()
    {
        return memberName;
    }

    string getPhone()
    {
        return phoneNumber;
    }

    static bool isValidPhone(string phone)
    {
        int digitCount = 0;

        for (char ch : phone)
        {
            if (isdigit(static_cast<unsigned char>(ch)))
                digitCount++;

            else if (ch != '+' && ch != '-' &&
                     ch != ' ' && ch != '(' && ch != ')')
                return false;
        }

        return digitCount >= 10 && digitCount <= 15;
    }
};

#endif
