/************************************************************************
    created:    Tue Feb 28 2006
    author:     Paul D Turner <paul@cegui.org.uk>
*************************************************************************/
/***************************************************************************
 *   Copyright (C) 2004 - 2006 Paul D Turner & The CEGUI Development Team
 *
 *   Permission is hereby granted, free of charge, to any person obtaining
 *   a copy of this software and associated documentation files (the
 *   "Software"), to deal in the Software without restriction, including
 *   without limitation the rights to use, copy, modify, merge, publish,
 *   distribute, sublicense, and/or sell copies of the Software, and to
 *   permit persons to whom the Software is furnished to do so, subject to
 *   the following conditions:
 *
 *   The above copyright notice and this permission notice shall be
 *   included in all copies or substantial portions of the Software.
 *
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 *   EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 *   MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 *   IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR
 *   OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 *   ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
 *   OTHER DEALINGS IN THE SOFTWARE.
 ***************************************************************************/
#include "CEGUI/Event.h"
#include "CEGUI/EventArgs.h"

#include <algorithm>

namespace CEGUI
{

//----------------------------------------------------------------------------//
Event::Event(const String& name) :
    d_name(name)
{
}

//----------------------------------------------------------------------------//
Event::~Event()
{
    unsubscribeAll();
}

//----------------------------------------------------------------------------//
Event::Connection Event::subscribe(const Event::Subscriber& slot)
{
    return subscribe(static_cast<Group>(-1), slot);
}

//----------------------------------------------------------------------------//
Event::Connection Event::subscribe(Event::Group group, const Event::Subscriber& slot)
{
    Event::Connection c(new BoundSlot(group, slot, *this));
    d_slots.insert(std::pair<Group, Connection>(group, c));
    return c;
}

//----------------------------------------------------------------------------//
void Event::unsubscribeAll()
{
    for (auto& groupAndSlot : d_slots)
    {
        // Make all subscribed slots invalid because we can't control their lifetime
        groupAndSlot.second->d_event = nullptr;
        groupAndSlot.second->d_subscriber->cleanup();

        if (d_isBeingInvoked)
            groupAndSlot.second = nullptr;
    }

    if (!d_isBeingInvoked)
        d_slots.clear();
}

//----------------------------------------------------------------------------//
void Event::operator()(EventArgs& args)
{
    const bool wasBeingInvoked = d_isBeingInvoked;
    d_isBeingInvoked = true;

    for (const auto& groupAndSlot : d_slots)
    {
        // Hold a strong reference to prevent self-destruction
        const Connection curr = groupAndSlot.second;
        if (curr && curr->connected() && (*curr->d_subscriber)(args))
            ++args.handled;
    }

    d_isBeingInvoked = wasBeingInvoked;
    if (d_isBeingInvoked)
        return;

    // Detach inactive slots before releasing captures that may call back into this event.
    decltype(d_slots) disconnected;
    for (auto it = d_slots.begin(); it != d_slots.end(); )
    {
        if (!it->second)
            it = d_slots.erase(it);
        else if (!it->second->d_event)
            disconnected.insert(d_slots.extract(it++));
        else
            ++it;
    }

    for (const auto& groupAndSlot : disconnected)
        groupAndSlot.second->d_subscriber->cleanup();
}

//----------------------------------------------------------------------------//
void Event::unsubscribe(const BoundSlot& slot)
{
    // BoundSlot has marked the connection inactive. Dispatch still owns it until it returns.
    if (d_isBeingInvoked)
        return;

    // Try to find the slot in our collection
    auto it = std::find_if(d_slots.begin(), d_slots.end(), [&slot](const std::pair<const Group, Connection>& groupAndSlot)
    {
        return (*groupAndSlot.second) == slot;
    });

    if (it != d_slots.end())
    {
        // Remove the connection before destroying captures that may call back into the event.
        auto disconnected = d_slots.extract(it);
        disconnected.mapped()->d_subscriber->cleanup();
    }
}

//----------------------------------------------------------------------------//

}
