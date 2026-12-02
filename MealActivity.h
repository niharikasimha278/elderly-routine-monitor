
#ifndef MEAL_ACTIVITY_H
#define MEAL_ACTIVITY_H

#include "Activity.h"

class MealActivity : public Activity
{
public:
    MealActivity(string time)
        : Activity("Meal", time)
    {
    }

    void display() override
    {
        cout << "Meal Reminder - ";
        Activity::display();
    }
};

#endif
