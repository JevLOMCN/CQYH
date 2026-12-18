"""Reuse the owned-role acceptance runner for the sequential profession review."""
import sys
from run_archer_suite import SUITES,main

SUITES['rogue-core']=[
    ('rogue-blink','probe_rogue_core.py','blink','0'),
    ('rogue-blink-range','probe_rogue_core.py','blink','2'),
    ('rogue-blink-speed','probe_rogue_core.py','blink','3'),
    ('rogue-precision','probe_rogue_core.py','precision','0'),
    ('rogue-chaos-stab','probe_rogue_core.py','precision','2'),
    ('rogue-stealth','probe_rogue_core.py','stealth','0'),
    ('rogue-stealth-speed','probe_rogue_core.py','stealth','1'),
    ('rogue-stealth-break-hit','probe_rogue_core.py','stealth','2'),
    ('rogue-stealth-extended','probe_rogue_core.py','stealth','3'),
    ('rogue-stealth-expiry','probe_rogue_core.py','expiry','0'),
]
SUITES['attack-types']=[
    ('archery-guard-and-wind','probe_archer_protection.py','3'),
    ('stab-guard','probe_archer_protection.py','2'),
    ('archery-rapid','probe_archer_rapid.py','0'),
    ('archery-scatter','probe_archer_area.py','2045','0'),
    ('archery-piercing-burn','probe_archer_effects.py','2050','1'),
]
SUITES['rogue-guard']=[
    ('guard-base','probe_rogue_guard.py','0'),
    ('guard-mourning','probe_rogue_guard.py','1'),
    ('guard-iron','probe_rogue_guard.py','2'),
    ('guard-dark-range','probe_rogue_guard.py','3'),
]
SUITES['rogue-guard-cleanup']=[
    ('guard-map-cleanup','probe_rogue_guard.py','1','map'),
    ('guard-logout-cleanup','probe_rogue_guard.py','1','logout'),
]
SUITES['rogue-smoke']=[
    ('smoke-base','probe_rogue_smoke.py','0'),
    ('smoke-slow','probe_rogue_smoke.py','3'),
    ('smoke-burst','probe_rogue_smoke.py','4'),
]
SUITES['rogue-sacrifice']=[
    ('sacrifice-base','probe_rogue_sacrifice.py','0'),
    ('sacrifice-blood','probe_rogue_sacrifice.py','1'),
    ('sacrifice-extend','probe_rogue_sacrifice.py','2'),
    ('sacrifice-duration','probe_rogue_sacrifice.py','3'),
]
SUITES['rogue-hunt']=[
    ('smoke-burst','probe_rogue_smoke.py','4'),
    ('hunt-base','probe_rogue_hunt.py','0'),
    ('hunt-four','probe_rogue_hunt.py','1'),
    ('hunt-cooldown','probe_rogue_hunt.py','2'),
    ('hunt-chase','probe_rogue_hunt.py','3'),
]
SUITES['rogue-dart']=[
    ('dart-delay','probe_rogue_dart.py','0'),
    ('dart-pursuit','probe_rogue_dart.py','1'),
    ('dart-recast-alias','probe_rogue_dart.py','1','alias'),
    ('dart-one-hop-spread','probe_rogue_dart.py','2'),
]
SUITES['rogue-kick']=[('kick-base','probe_rogue_kick.py','0'),('kick-surround','probe_rogue_kick.py','1'),('kick-dragon','probe_rogue_kick.py','2'),('kick-binding','probe_rogue_kick.py','3')]
SUITES['rogue-precision']=[('precision-shadow','probe_rogue_precision.py','4'),('precision-flash','probe_rogue_precision.py','5'),('precision-kill-heal','probe_rogue_kill_heal.py')]
SUITES['rogue-cold']=[('cold-dash','probe_rogue_cold.py','0'),('cold-spirit-dash','probe_rogue_cold.py','1'),('cold-cripple','probe_rogue_cold.py','2'),('cold-speed','probe_rogue_cold.py','3')]
SUITES['rogue-combo-extras']=[('flame-dragon','probe_rogue_combo_extras.py','dragon'),('flame-burn','probe_rogue_combo_extras.py','burn'),('scythe-fire','probe_rogue_combo_extras.py','fire'),('scythe-kill-refresh','probe_rogue_combo_extras.py','refresh')]
SUITES['rogue-npc-extras']=[('slaughter-normal','probe_rogue_npc_extras.py','normal'),('slaughter-critical','probe_rogue_npc_extras.py','crit'),('precision-judgment','probe_rogue_npc_extras.py','judgment')]
SUITES['rogue-backstab']=[('critical-front','probe_rogue_backstab.py','front'),('critical-behind','probe_rogue_backstab.py','behind')]
SUITES['rogue-secondary']=[
    ('basic-cold','probe_rogue_secondary.py','cold'),
    ('basic-dart','probe_rogue_secondary.py','dart'),
    ('rain-of-flowers','probe_rogue_secondary.py','flowers'),
    ('night-end','probe_rogue_secondary.py','night'),
]
SUITES['rogue-strengthen']=[('enhanced-stealth','probe_rogue_strengthen.py','stealth'),('enhanced-poison','probe_rogue_strengthen.py','poison'),('enhanced-poison-cooldown','probe_rogue_enhanced_cooldown.py')]
SUITES['spear-switches']=[(name,'probe_spear_switches.py',name) for name in ('sweep','dragon','cloud')]
SUITES['spear-steed']=[('steed-natural','probe_spear_steed.py','0','natural'),('steed-early-cooldown','probe_spear_steed.py','0'),('steed-break-army','probe_spear_steed.py','1'),('steed-rescue','probe_spear_steed.py','2')]
SUITES['spear-army-steed']=[('army-base','probe_spear_army.py','0'),('army-extended','probe_spear_army.py','1')]+SUITES['spear-steed']
SUITES['spear-support']=[('realm-fury','probe_spear_support.py','realm','0'),('realm-roaming','probe_spear_support.py','realm-roaming','0'),('realm-self','probe_spear_support.py','realm','1'),('roar-flat','probe_spear_support.py','roar','0'),('roar-decay','probe_spear_support.py','roar','2'),('roar-far','probe_spear_support.py','roar-far','3'),('burn-four-directions','probe_spear_support.py','1216'),('dragon-eight-wilds','probe_spear_support.py','1217')]
SUITES['spear-support-steed']=SUITES['spear-steed'][1:]+SUITES['spear-support']
SUITES['spear-blood-support']=[('blood-base','probe_spear_blood.py','outgoing','0'),('blood-fast','probe_spear_blood.py','outgoing','2'),('blood-duration','probe_spear_blood.py','outgoing','1'),('blood-dual','probe_spear_blood.py','outgoing','3'),('blood-incoming','probe_spear_blood.py','incoming','0')]+SUITES['spear-support']
SUITES['spear-strengthen']=[('thrust-armor','probe_spear_strengthen.py','armor'),('hook-strengthen','probe_spear_strengthen.py','hook')]
SUITES['spear-extra-verify']=SUITES['spear-support'][4:]+SUITES['spear-strengthen']
SUITES['spear-charges']=[('thrust-two','probe_spear_charges.py','0'),('thrust-three','probe_spear_charges.py','1'),('thrust-charge-save','probe_spear_charges.py','0','saved')]
SUITES['spear-intermediate']=[(name,'probe_spear_intermediate.py',name) for name in ('execution','focus','heal')]
SUITES['spear-intermediate-player']=[(name,'probe_spear_intermediate.py',name) for name in ('focus-player','heal')]
SUITES['spear-runes']=[(name,'probe_spear_runes.py',name) for name in ('wind','chaos','dragon-tear','lightning','field','bleed','vulnerability')]
SUITES['spear-books']=[(name,'probe_spear_books.py',name) for name in ('dragon','thrust')]
SUITES['spear-parry']=[('parry-'+name,'probe_spear_parry.py',name) for name in ('base','gold','heal','ranged')]
SUITES['spear-rune-acceptance']=SUITES['spear-intermediate-player']+SUITES['spear-runes']+SUITES['spear-books']+SUITES['spear-parry']
SUITES['warrior-awakened']=[('dragon-sky','probe_warrior_awakened.py','1044'),('shattered-mountains','probe_warrior_awakened.py','1045')]
SUITES['warrior-defense']=[('ward-base','probe_warrior_defense.py','ward','0'),('ward-thick','probe_warrior_defense.py','ward','1'),('ward-long','probe_warrior_defense.py','ward','2'),('ward-player-slow','probe_warrior_defense.py','ward-slow'),*[(f'bell-{rune}','probe_warrior_defense.py','bell',str(rune)) for rune in range(4)],('bell-npc','probe_warrior_defense.py','bell-npc'),('bell-magic','probe_warrior_defense.py','bell-magic'),('bell-natural-refund','probe_warrior_defense.py','bell-expiry')]
SUITES['warrior-sun']=[(f'sun-r{rune}','probe_warrior_combat.py','sun',str(rune)) for rune in range(4)]
SUITES['warrior-variants']=[(f'{name}-r{rune}','probe_warrior_combat.py',name,str(rune)) for name,maximum in (('stab',3),('moon',3),('fire',3),('explosion',2),('thunder',3),('dragon',3)) for rune in range(1,maximum+1)]
SUITES['warrior-shield']=[(name,'probe_warrior_shield.py',name) for name in ('exclude','break')]
SUITES['warrior-parry']=[(name,'probe_warrior_parry.py',name) for name in ('field','dash')]
SUITES['warrior-final-boundaries']=[
    ('power-wave-npc','probe_warrior_power_wave.py','npc'),
    ('power-wave-player','probe_warrior_power_wave.py','player'),
    ('shield-exclude','probe_warrior_shield.py','exclude'),
    ('shield-break','probe_warrior_shield.py','break'),
    ('parry-field','probe_warrior_parry.py','field'),
    ('parry-dash','probe_warrior_parry.py','dash'),
    ('focus-npc-player','probe_warrior_focus.py'),
]
SUITES['warrior-utility']=[('charge','probe_warrior_utility.py','charge'),('roar','probe_warrior_utility.py','roar'),('enhanced-charge','probe_warrior_utility.py','enhanced-charge'),('enhanced-power','probe_warrior_power.py')]
SUITES['warrior-combat']=[(name,'probe_warrior_combat.py',name) for name in ('normal','stab','moon','fire','sun','explosion','thunder','dragon','basic-fire','basic-moon')]
SUITES['spear-protection']=[('crystal-shield','probe_spear_protection.py','shield'),('parry-dodge','probe_spear_protection.py','dodge'),('thrust-six','probe_spear_foundation.py','thrust','3'),('thrust-blocked-hit','probe_spear_foundation.py','thrust-hit','0')]
SUITES['spear-foundation']=[
    ('fury-scale','probe_spear_foundation.py','modes','1'),
    ('fury-double','probe_spear_foundation.py','modes','2'),
    ('thrust-six','probe_spear_foundation.py','thrust','3'),
    ('thrust-blocked-hit','probe_spear_foundation.py','thrust-hit','0'),
]
if __name__=='__main__':sys.exit(main())
