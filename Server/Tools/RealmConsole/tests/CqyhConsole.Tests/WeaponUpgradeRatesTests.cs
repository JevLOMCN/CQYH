using CqyhConsole.Core;
namespace CqyhConsole.Tests;
public class WeaponUpgradeRatesTests
{
    [Fact] public void DefaultsDoNotOverrideReferenceChance(){var d=WeaponUpgradeRates.Defaults();Assert.False(d.Enabled);Assert.Equal(7,d.Percent.Length);}
    [Fact] public void EveryStepAndEveryAllowedRateRoundTrips(){for(int step=0;step<7;step++)for(int rate=10;rate<=100;rate+=10){var n=Enumerable.Repeat(100,7).ToArray();n[step]=rate;var d=WeaponUpgradeRates.Parse(WeaponUpgradeRates.Serialize(new(true,n)));Assert.True(d.Enabled);Assert.Equal(n,d.Percent);}}
    [Theory][InlineData(0)][InlineData(5)][InlineData(11)][InlineData(99)][InlineData(101)] public void InvalidRateRejected(int rate){var n=Enumerable.Repeat(100,7).ToArray();n[3]=rate;Assert.Throws<InvalidDataException>(()=>WeaponUpgradeRates.Serialize(new(true,n)));}
    [Fact] public void DuplicateAndPartialConfigRejected(){var valid=WeaponUpgradeRates.Serialize(WeaponUpgradeRates.Defaults());Assert.Throws<InvalidDataException>(()=>WeaponUpgradeRates.Parse(valid+"step1=10\n"));Assert.Throws<InvalidDataException>(()=>WeaponUpgradeRates.Parse("enabled=1\nstep1=10\n"));Assert.Throws<InvalidDataException>(()=>WeaponUpgradeRates.Parse(valid.Replace("enabled=0","enabled=2")));}
}
