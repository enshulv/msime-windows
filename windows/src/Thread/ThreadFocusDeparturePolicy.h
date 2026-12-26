#pragma once

class ThreadFocusDeparture
{
  public:
    bool Note(unsigned long foregroundProcessId, unsigned long currentProcessId)
    {
        const bool elsewhere = foregroundProcessId != currentProcessId;
        foregroundMayHaveLeft_ = foregroundMayHaveLeft_ || elsewhere;
        return elsewhere && foregroundProcessId != 0;
    }

    bool TakeServerCopyLost(bool claimedByAnotherThread)
    {
        const bool lost = foregroundMayHaveLeft_ || claimedByAnotherThread;
        foregroundMayHaveLeft_ = false;
        return lost;
    }

  private:
    bool foregroundMayHaveLeft_ = false;
};
