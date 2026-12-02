

#ifndef CUSTOM_ACTIVITY_H
#define CUSTOM_ACTIVITY_H

#include "Activity.h"

class CustomActivity : public Activity
{
public:

    CustomActivity(string name, string time)
        : Activity(name, time)
    {
    }

    void display() override
    {
        cout << "Custom Reminder - ";
        Activity::display();
    }
};

#endif
