
#ifndef MEDICATION_ACTIVITY_H
#define MEDICATION_ACTIVITY_H

#include "Activity.h"

class MedicationActivity : public Activity
{
public:
    MedicationActivity(string time)
        : Activity("Medication", time)
    {
    }

    void display() override
    {
        cout << "Medicine Reminder - ";
        Activity::display();
    }
};

#endif
