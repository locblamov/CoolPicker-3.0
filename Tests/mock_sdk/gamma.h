#pragma once

struct MockGammaMgr
{
    bool enabled = true;
    float displayGamma = 2.2f;
    bool IsEnabled() const { return enabled; }
    float GetDisplayGamma() const { return displayGamma; }
};

inline MockGammaMgr gammaMgr;
