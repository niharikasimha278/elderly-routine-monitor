
#ifndef FAMILY_OBSERVER_H
#define FAMILY_OBSERVER_H

#include <iostream>
#include <string>
using namespace std;

class FamilyObserver
{
public:
    virtual void update(string activityName, string scheduledTime) = 0;

    virtual ~FamilyObserver() {}
};

#endif
