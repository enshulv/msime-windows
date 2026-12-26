#pragma once

inline bool ForegroundBelongsToAnotherProcess(unsigned long foregroundProcessId, unsigned long currentProcessId)
{
    return foregroundProcessId != 0 && foregroundProcessId != currentProcessId;
}
