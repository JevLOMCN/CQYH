#pragma once

// Range rejection only. Passing this test does not prove object lifetime.
// Store no object pointers and never read through the candidate in this check.
struct FGCReferenceRange
{
    UPTRINT Low;
    UPTRINT High;
    FGCReferenceRange(UPTRINT InLow, UPTRINT InHigh): Low(InLow), High(InHigh) {}
    FORCEINLINE UBOOL Reject(UPTRINT Address) const
    {
        return Address != 0 && (Address < Low || Address > High);
    }
};
