
#ifndef WALK_ACTIVITY_H
#define WALK_ACTIVITY_H

#include "Activity.h"

class WalkActivity : public Activity
{
public:
    WalkActivity(string time)
        : Activity("Walking", time)
    {
    }

    void display() override
    {
        cout << "Walking Reminder - ";
        Activity::display();
    }
};

#endif
