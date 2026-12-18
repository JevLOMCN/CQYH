#pragma once

namespace cqyh::guild {

constexpr int DonationAllowance(int dailyLimit, int alreadyDonated)
{
    return dailyLimit > alreadyDonated ? dailyLimit - alreadyDonated : 0;
}

// The player pays and earns contribution on the full confirmed amount. Only
// the vault credit is capped. Compare remaining room before adding.
constexpr int VaultAfterDonation(int current, int capacity, int amount)
{
    const int room = capacity > current ? capacity - current : 0;
    return current + (amount < room ? amount : room);
}

} // namespace cqyh::guild
