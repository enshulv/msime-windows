#pragma once

#include "../IPC/LocalResetText.h"

class ThreadFocusDeparture
{
  public:
    bool Note(unsigned long foregroundProcessId, unsigned long focusProcessId, unsigned long currentProcessId)
    {
        const bool elsewhere = foregroundProcessId != currentProcessId;
        const bool focusElsewhere = focusProcessId != 0 && focusProcessId != currentProcessId;
        mayHaveLeft_ = mayHaveLeft_ || elsewhere || focusElsewhere;
        return elsewhere && foregroundProcessId != 0;
    }

    bool TakeServerCopyLost(bool lostOtherwise)
    {
        const bool lost = mayHaveLeft_ || lostOtherwise;
        mayHaveLeft_ = false;
        return lost;
    }

    LocalResetText TakeDocumentSwitchText(bool lostOtherwise)
    {
        return TakeServerCopyLost(lostOtherwise) ? LocalResetText::Keep : LocalResetText::KeepBehindQueuedSessions;
    }

  private:
    bool mayHaveLeft_ = false;
};
