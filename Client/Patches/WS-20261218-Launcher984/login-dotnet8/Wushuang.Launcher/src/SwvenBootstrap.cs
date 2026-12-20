using System.IO.Compression;

using System.Reflection;

using System.Security.Cryptography;

using System.Text.Json;



namespace Wushuang.Launcher;



/// <summary>All files originate in this executable, never in a downloaded archive.</summary>

internal static class SwvenBootstrap

{

    internal sealed record Entry(string Path, long Length, string Sha256) { public Entry() : this("", 0L, "") { } }

    private sealed record Manifest(Entry[] Files) { public Manifest() : this(Array.Empty<Entry>()) { } }

    private const string OldPak = "692F41304A7C868C074AEC779C5CA22DE64FE476EF06FBF9B8CABE3DAA82A7B6";

    private const string MallPatch = "patches/mall-default.entry";

    private const string MallArchive = "MMOGame/CookedPC/00042.pak";

    private const string MallMember = @"MMOContent\08.UI\UI_Mall.upk";

    private const string StockMall = "B58A11E9303A394823E172DAE8D318FA5B96159EE11B4E5DEBB2991F6C34F924";

    private static readonly (string Path, string Member, string Stock)[] SorcererHitPatches = {

        ("patches/sorcerer-hit/3200_CQ_NormalAttack.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3200_CQ_NormalAttack.upk", "9EC0BC7A05D31BF7ED15FB68C7F8D8DAD998726EACDDF865DAC6BF454A8F025E"),

        ("patches/sorcerer-hit/3201_CQ_DemonMissile.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3201_CQ_DemonMissile.upk", "66FA0A4703AF854BAF6F526EEB0DA39F8672779227C585284A3BE2ED2042F3C1|E076265C60E0330EE0739E80C518DAA53483A67798A989320B8C1FA730194606"),

        ("patches/sorcerer-hit/3202_CQ_SoulTrap.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3202_CQ_SoulTrap.upk", "6E50D23368773B224B3922B8119BC185261EAF52F353931FF53BB19D7B0BEE82"),

        ("patches/sorcerer-hit/3203_CQ_WarSoul.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3203_CQ_WarSoul.upk", "A47E7D8A11B50BC545E7F60F5BC9A7D56745672F7D42CE543B90052910FBF907"),

        ("patches/sorcerer-hit/3205_CQ_CurseSoul.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3205_CQ_CurseSoul.upk", "0228FC0F3EDB1612D9B8E1A708F02DE0C6C95D8D1142D605E752DD57AE97ACF9"),

        ("patches/sorcerer-hit/3206_CQ_DemonSoulChange.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3206_CQ_DemonSoulChange.upk", "DF76D6603E2739FE0CCAE85F8BBD7B4BB209533B5F25F413735672FDAD16B389"),

        ("patches/sorcerer-hit/3210_CQ_SoulPuncture.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3210_CQ_SoulPuncture.upk", "025BD09F55D8DC6E0E9A8B8E9294B591F1983BB3817CA95701AA3CC3CF0672FB"),

        ("patches/sorcerer-hit/3211_CQ_ResentmentSwamp.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3211_CQ_ResentmentSwamp.upk", "1A1CDBF001E7C846EB4E9F553D77529AF40E5491E56B41EAAFE15ECF9B4FF7B7"),

        ("patches/sorcerer-hit/3214_CQ_SoulGuardian.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3214_CQ_SoulGuardian.upk", "3033FFCF60534A84A8A5781888FA8F4CE7B3CFBF81E520402F05C7E0FD45D521"),

        ("patches/sorcerer-hit/3216_CQ_DemonGrip.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3216_CQ_DemonGrip.upk", "6E0EB15F251E93CD78C0729FC1A32784FF1767B004078A4F7C907251A4399769"),

        ("patches/sorcerer-hit/3217_CQ_PrimaryDemonMissile.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3217_CQ_PrimaryDemonMissile.upk", "0DED0DDAE81BDDB2AA4A5E59D1F24FEC80AD30C959ED606FADFC70825EB24EE4|085B1BA1AAE5A1B51494395A331107580F031706DB93464A4E956B766E4F1ABC"),

        ("patches/sorcerer-hit/3219_UlimateAttack.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3219_UlimateAttack.upk", "0536CAEA9EA0E5BE39AC42F7FA7C6FBEBF642FB489FD4D9A2A75CB68C713EF38"),

        ("patches/sorcerer-hit/3220_KaitianAttack.upk.entry", @"MMOContent\06_Ability\01_Players\07_Sorcerer\3220_KaitianAttack.upk", "636742AC6A3AED6CBF00A912D2E0A16E63F79D5B8F2758871D92E0FF8ABCE619"),

    };

    private static readonly (string Path, string Member, string Stock)[] SorcererAnimationPatches = {

        ("patches/sorcerer-animation/YS_F_Animation_Encode.upk.entry", @"MMOContent\02_Characters\Encode\YS\YS_F_Animation_Encode.upk", "0A710D2FB2DE34F0CE6452DE94E86E2D7AC0FB5F0B43D6E916E4C3B5A055C8BF"),

        ("patches/sorcerer-animation/YS_M_Animation_Encode.upk.entry", @"MMOContent\02_Characters\Encode\YS\YS_M_Animation_Encode.upk", "255984F820B52496165420A44B2047E7A6ED2874B21A43D15E91124A73CDF3B6"),

    };

    private static readonly (string Path, string Member, string Stock)[] SunwearPatches = {
        ("patches/sunwear/ag_f_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ag_f_sunwear.upk", ""),
        ("patches/sunwear/ag_m_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ag_m_sunwear.upk", ""),
        ("patches/sunwear/ar_f_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ar_f_sunwear.upk", ""),
        ("patches/sunwear/ar_m_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ar_m_sunwear.upk", ""),
        ("patches/sunwear/ma_f_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ma_f_sunwear.upk", ""),
        ("patches/sunwear/ma_m_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ma_m_sunwear.upk", ""),
        ("patches/sunwear/sp_f_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\sp_f_sunwear.upk", ""),
        ("patches/sunwear/sp_m_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\sp_m_sunwear.upk", ""),
        ("patches/sunwear/ta_f_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ta_f_sunwear.upk", ""),
        ("patches/sunwear/ta_m_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ta_m_sunwear.upk", ""),
        ("patches/sunwear/wa_f_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\wa_f_sunwear.upk", ""),
        ("patches/sunwear/wa_m_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\wa_m_sunwear.upk", ""),
        ("patches/sunwear/ys_f_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ys_f_sunwear.upk", ""),
        ("patches/sunwear/ys_m_sunwear.upk.entry", @"MMOContent\12_EncodeRes\Couture\ys_m_sunwear.upk", ""),
        ("patches/sunwear/Sunwear_Set.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\Sunwear_Set.upk", ""),
    };
    private static readonly (string Path, string Member, string Stock)[] SeasidePatches = {
        ("patches/seaside/ag_f_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ag_f_seaside.upk", ""),
        ("patches/seaside/ag_m_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ag_m_seaside.upk", ""),
        ("patches/seaside/ar_f_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ar_f_seaside.upk", ""),
        ("patches/seaside/ar_m_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ar_m_seaside.upk", ""),
        ("patches/seaside/ma_f_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_f_seaside.upk", ""),
        ("patches/seaside/ma_m_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_m_seaside.upk", ""),
        ("patches/seaside/sp_f_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\sp_f_seaside.upk", ""),
        ("patches/seaside/sp_m_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\sp_m_seaside.upk", ""),
        ("patches/seaside/seaside_set.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\seaside_set.upk", ""),
        ("patches/seaside/ta_f_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ta_f_seaside.upk", ""),
        ("patches/seaside/ta_m_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ta_m_seaside.upk", ""),
        ("patches/seaside/wa_f_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\wa_f_seaside.upk", ""),
        ("patches/seaside/wa_m_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\wa_m_seaside.upk", ""),
        ("patches/seaside/ys_f_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ys_f_seaside.upk", ""),
        ("patches/seaside/ys_m_seaside.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ys_m_seaside.upk", ""),
        ("patches/seaside/SummerEffect.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\SummerEffect.upk", ""),
        ("patches/seaside/mou_beachraft_01.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\mou_beachraft_01.upk", ""),
    };
    private static readonly (string Path, string Member, string Stock)[] CouturePatches = {
        ("patches/couture/ag_f_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ag_f_apparel_04.upk", ""),
        ("patches/couture/ag_f_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ag_f_apparel_06.upk", ""),
        ("patches/couture/ag_f_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ag_f_apparel_08.upk", ""),
        ("patches/couture/ag_m_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ag_m_apparel_04.upk", ""),
        ("patches/couture/ag_m_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ag_m_apparel_06.upk", ""),
        ("patches/couture/ag_m_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ag_m_apparel_08.upk", ""),
        ("patches/couture/ar_f_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ar_f_apparel_04.upk", ""),
        ("patches/couture/ar_f_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ar_f_apparel_06.upk", ""),
        ("patches/couture/ar_f_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ar_f_apparel_08.upk", ""),
        ("patches/couture/ar_m_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ar_m_apparel_04.upk", ""),
        ("patches/couture/ar_m_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ar_m_apparel_06.upk", ""),
        ("patches/couture/ar_m_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ar_m_apparel_08.upk", ""),
        ("patches/couture/ma_f_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_f_apparel_04.upk", ""),
        ("patches/couture/ma_f_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_f_apparel_06.upk", ""),
        ("patches/couture/ma_f_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_f_apparel_08.upk", ""),
        ("patches/couture/ma_m_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_m_apparel_04.upk", ""),
        ("patches/couture/ma_m_apparel_05.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_m_apparel_05.upk", ""),
        ("patches/couture/ma_m_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_m_apparel_06.upk", ""),
        ("patches/couture/ma_m_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_m_apparel_08.upk", ""),
        ("patches/couture/sp_f_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\sp_f_apparel_04.upk", ""),
        ("patches/couture/sp_f_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\sp_f_apparel_06.upk", ""),
        ("patches/couture/sp_f_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\sp_f_apparel_08.upk", ""),
        ("patches/couture/sp_m_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\sp_m_apparel_04.upk", ""),
        ("patches/couture/sp_m_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\sp_m_apparel_06.upk", ""),
        ("patches/couture/sp_m_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\sp_m_apparel_08.upk", ""),
        ("patches/couture/ta_f_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ta_f_apparel_04.upk", ""),
        ("patches/couture/ta_f_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ta_f_apparel_06.upk", ""),
        ("patches/couture/ta_f_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ta_f_apparel_08.upk", ""),
        ("patches/couture/ta_m_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ta_m_apparel_04.upk", ""),
        ("patches/couture/ta_m_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ta_m_apparel_06.upk", ""),
        ("patches/couture/ta_m_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ta_m_apparel_08.upk", ""),
        ("patches/couture/wa_f_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\wa_f_apparel_04.upk", ""),
        ("patches/couture/wa_f_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\wa_f_apparel_06.upk", ""),
        ("patches/couture/wa_f_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\wa_f_apparel_08.upk", ""),
        ("patches/couture/wa_m_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\wa_m_apparel_04.upk", ""),
        ("patches/couture/wa_m_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\wa_m_apparel_06.upk", ""),
        ("patches/couture/wa_m_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\wa_m_apparel_08.upk", ""),
        ("patches/couture/robe_res_01.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\robe_res_01.upk", ""),
        ("patches/couture/robe_res_03.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\robe_res_03.upk", ""),
        ("patches/couture/ys_f_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ys_f_apparel_04.upk", ""),
        ("patches/couture/ys_f_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ys_f_apparel_06.upk", ""),
        ("patches/couture/ys_f_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ys_f_apparel_08.upk", ""),
        ("patches/couture/ys_m_apparel_04.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ys_m_apparel_04.upk", ""),
        ("patches/couture/ys_m_apparel_06.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ys_m_apparel_06.upk", ""),
        ("patches/couture/ys_m_apparel_08.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ys_m_apparel_08.upk", ""),
        ("patches/couture/ag_f_coastfx.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ag_f_coastfx.upk", ""),
        ("patches/couture/ar_f_coastfx.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ar_f_coastfx.upk", ""),
        ("patches/couture/ma_f_coastfx.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ma_f_coastfx.upk", ""),
        ("patches/couture/sp_f_coastfx.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\sp_f_coastfx.upk", ""),
        ("patches/couture/ta_f_coastfx.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ta_f_coastfx.upk", ""),
        ("patches/couture/wa_f_coastfx.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\wa_f_coastfx.upk", ""),
        ("patches/couture/ys_f_coastfx.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\ys_f_coastfx.upk", ""),
        ("patches/couture/coastfx_set.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\coastfx_set.upk", "|12BCC37660B6F6BBAE88BDD2309702BB4E8D4E983E86AB058385CCDB227BA362"),
    };

    private static readonly (string Path, string Member, string Stock)[] ShirtPatches = {
        ("patches/cloth-native/Couture_Set.upk.entry", @"MMOContent\02_EquipAppearence\03_Armors\Common\Couture_Set.upk", "630B6671C36D076CD3D4A1890354C50815B7DB20C42FA42454123FD973450CF9")
    };
    private static readonly (string Path, string Member, string Stock)[] MountModelPatches = {

        ("patches/mount-models/GamePlayData.upk.entry", @"MMOContent\05.Archetype\06.ManagerData\GamePlayData.upk", "79156C0088F446FB527C0196EE9D3A1E81164180AC7DCA26480234D80BAB713D"),

        ("patches/mount-models/WSLegacyMountData.upk.entry", @"MMOContent\10_AVATAR\MountAvaDat\WSLegacyMountData.upk", ""),

        ("patches/mount-models/Mou_Elephant_01.upk.entry", @"MMOContent\12_EncodeRes\Mount\Mou_Elephant_01.upk", ""),

        ("patches/mount-models/Mou_Surfboard_01.upk.entry", @"MMOContent\12_EncodeRes\Mount\Mou_Surfboard_01.upk", ""),

        ("patches/mount-models/JoyfulSummer.upk.entry", @"MMOContent\03_FX\Spells\common\JoyfulSummer.upk", ""),

    };

    private static readonly (string Path, string Member, string Stock)[] MountAvatarPatches = {

        ("patches/mount-avatars/MountAD_C_01.upk.entry", @"MMOContent\10_AVATAR\MountAvaDat\MountAD_C_01.upk", "68600209C077E79DFACC1C36348CFD8EE1E71E1955F311E42A9E2DEC978DB8B8"),

    };

    private static readonly (string Path, string Member, string Stock)[] NativeSkillPatches = {
        ("patches/native-skill/UI_SkillTree.upk.entry", @"MMOContent\08.UI\UI_SkillTree.upk", "0620F645D4017B4020413B94906B5CB40D095D678FF8E2BF2689290A654353C1|90806A56A667395AFA42C3B65D7F1E42937ADCDAECF6EF21EE01710B6E56CB13"),
    };
    private static readonly (string Path, string Member, string Stock)[] ExplosionSwordPatches = {
        ("patches/warrior/ExplosionSword.upk.entry", @"MMOContent\06_Ability\01_Players\01_Warrior\1042_cq_ExplosionSword.upk", "530678A3D161F49FE1B43B2B92DE44423CC499B3E098764B476C6AB0135327FD|07EFEC62F85BF22A667E493284E2526A46771CC6F7567D2AF56253D615955B29|EE0E35FBA52E93FC51812D07BF0119330C8E5D635A68C4CCE9ED73AA9C34C2BA"),
    };

    private static readonly (string Path, string Member, string Stock)[] MountIconPatches = {

        ("patches/mount-icons/WSLegacyMountIcons.upk.entry", @"MMOContent\08.UI\WSLegacyMountIcons.upk", ""),

    };

    private static readonly (string Path, string Member, string Stock)[] PrivilegeTextPatches = {

        ("patches/privilege-text/MMOGame.int.entry", @"INT\MMOGame.int", "1D4C7F1DA0B65D0051D7A4875E785700E443D7E05CBF6432B305DA3FF4A4C53B"),

    };

    private static readonly (string Path, string Member, string Stock)[] PrivilegeCardPatches = {

        ("patches/privilege-card/UI_MonthlyCard.upk.entry", @"MMOContent\08.UI\UI_MonthlyCard.upk", "ED07E32705C488EE5A47628B3996049E57D6A7180782FB0F8DFDECB59F787F25"),

    };

    private static readonly (string Path, string Member, string Stock)[] MinimapLayoutPatches = {
        ("patches/minimap-layout/UI_Minimap.upk.entry", @"MMOContent\08.UI\UI_Minimap.upk", "E082169283F4B8AEC3BE6BE6AE929B6C0417C89F603F6573E577EAFFC3BB8293"),
        ("patches/minimap-layout/UI_Journey.upk.entry", @"MMOContent\08.UI\UI_Journey.upk", "D01549693A1AC18B685308CACD2C18083B426C2DB0FA9CF665E18BC3254CE1FB"),
        ("patches/minimap-layout/UI_QuestTrace.upk.entry", @"MMOContent\08.UI\UI_QuestTrace.upk", "C746B3EDB00E49216D40B5349321C84920F0442D65ABCA2D1923EB0EB7682010"),
    };

    private static readonly (string Path, string Member, string Stock)[] AttributeDisplayPatches = {
        ("patches/attribute-display/UI_CharactorWidget.upk.entry", @"MMOContent\08.UI\UI_CharactorWidget.upk", "E552531FD6BEF86E92EB8D5A63A2B42D38E129D118DDF1E3FDCF02350C44068A|28DFCA95FF06D1D9221577B1C2B7B2483BB98C6058A6F0BB61CC3BCBAF66890C"),
        ("patches/attribute-display/UI_EquipRefineAttr.upk.entry", @"MMOContent\08.UI\UI_EquipRefineAttr.upk", "CAB6DF7B51DBB0E00F592C2C14C90321FE7EB5C4293774687BDC98D10BE86D09|0A503C165C6E5ECBBA72167DE74D2F560F64F2A4ED9909E58CD6E394FDD54CB3|23FDD9D8F93078C8A39B2AB73E2200C1BEDCBF0FFBBBADB2C54F911794679916|9AD4E0CDAD1B3419B26107BD958861ECA8C25D73BFAEB8FEDA3CA6CB6218F3B1|658B8A1E1AC5C4C1B42CE7B9D04CC7CB4C9B9D5F1F49B7ADC342381307C93F0A"),
        ("patches/attribute-display/UI_MessageBox.upk.entry", @"MMOContent\08.UI\UI_MessageBox.upk", "1607F178F7B35D764D5FC551AE4CFDC41A339CC20675561E515C011ADC73A517"),
    };

    internal const string RoadBase="B7C39C78B4EE2C30F3C0BF0A5DBDD015FDF47FBAEEB9C7629F2D4E04F2DEF37D";
    internal const string Road99="B2C33722470174851CD7BC055198B6B73FF6A19D9DA0CFB6B76443603C8EEDDC";
    internal const string RoadPath="MMOGame/CookedPC/00040.pak";
    // GamePlayData.upk: MartialRoadMap.RequireLevel 45 -> 99. Never patch another layout.
    internal static bool ApplyRoadLevel(string path,string backups,CancellationToken ct)
    {
        if(!File.Exists(path))return false;
        if((File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0 ||
            (File.GetAttributes(System.IO.Path.GetDirectoryName(path)!)&FileAttributes.ReparsePoint)!=0)
            throw new InvalidDataException("资源路径经过链接。");
        var current=Digest(path);
        if(current==Road99)return true;
        if(current!=RoadBase)return false;
        EnsureClientWritable();
        ct.ThrowIfCancellationRequested();
        var temp=path+".road-"+Guid.NewGuid().ToString("N");
        var backup=Under(backups,"00040."+RoadBase+".pak");
        try{
            File.Copy(path,temp);
            using(var f=new FileStream(temp,FileMode.Open,FileAccess.ReadWrite,FileShare.None)){
                f.Position=234565793;
                if(f.ReadByte()!=185)throw new InvalidDataException("道途等级与原版不符。");
                f.Position--;f.WriteByte(181);f.Flush(true);
            }
            if(Digest(temp)!=Road99 || Digest(path)!=RoadBase)
                throw new InvalidDataException("道途资源校验失败。");
            if(!File.Exists(backup))File.Copy(path,backup);
            if(Digest(backup)!=RoadBase)throw new IOException("道途资源备份校验失败。");
            ct.ThrowIfCancellationRequested();
            EnsureClientWritable();
            File.Replace(temp,path,null);
            return true;
        }finally{if(File.Exists(temp))File.Delete(temp);}
    }

    private static string Digest(string file) { using var input = File.OpenRead(file); return Convert.ToHexString(SHA256.HashData(input)); }

    private static string Under(string root, string relative)

    {

        var full = System.IO.Path.GetFullPath(System.IO.Path.Combine(root, relative.Replace('/', System.IO.Path.DirectorySeparatorChar)));

        if (!full.StartsWith(System.IO.Path.GetFullPath(root).TrimEnd('\\') + "\\", StringComparison.OrdinalIgnoreCase))

            throw new InvalidDataException("内置组件路径无效。");

        return full;

    }

    private static bool Valid(string root, Entry[] entries) => entries.All(e =>

    {

        var p = Under(root, e.Path);

        return File.Exists(p) && new FileInfo(p).Length == e.Length && Digest(p).Equals(e.Sha256, StringComparison.OrdinalIgnoreCase);

    });

    private static async Task<FileStream> LockAsync(string path, CancellationToken ct)

    {

        for (int i = 0; ; i++)

        {

            ct.ThrowIfCancellationRequested();

            try { return new FileStream(path, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None); }

            catch (IOException) when (i < 100) { await Task.Delay(100, ct); }

        }

    }

    public static async Task<string> PrepareAsync(string clientRoot, Action<string> log, CancellationToken ct, LaunchStatus? status = null)

    {

        var assembly = typeof(SwvenBootstrap).Assembly;

        using var info = assembly.GetManifestResourceStream("Swven.Bootstrap.Manifest") ?? throw new InvalidDataException("登录器缺少内置组件清单。");

        using var bytes = new MemoryStream(); await info.CopyToAsync(bytes, ct);

        var manifestBytes = bytes.ToArray();

        var manifest = JsonSerializer.Deserialize<Manifest>(manifestBytes) ?? throw new InvalidDataException("组件清单无效。");

        if (manifest.Files.Length == 0 || manifest.Files.Select(e => e.Path).Distinct(StringComparer.OrdinalIgnoreCase).Count() != manifest.Files.Length)

            throw new InvalidDataException("组件清单重复或为空。");

        var version = Convert.ToHexString(SHA256.HashData(manifestBytes));

        var parent = System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "CQYHLauncher", "SwvenRuntime");

        Directory.CreateDirectory(parent);

        var cache = Under(parent, version);

        using (await LockAsync(Under(parent, version + ".lock"), ct))

        {

            bool Ready(string path)
            {
                try
                {
                    return Directory.Exists(path) && !File.GetAttributes(path).HasFlag(FileAttributes.ReparsePoint)
                        && Valid(path, manifest.Files);
                }
                catch (IOException) { return false; }
                catch (UnauthorizedAccessException) { return false; }
            }
            // Keep verified caches immutable. A session never needs a directory rename.
            if (!Ready(cache))
            {
                var reusable = Directory.EnumerateDirectories(parent, version + "-slot-*")
                    .FirstOrDefault(path => Guid.TryParseExact(System.IO.Path.GetFileName(path)[(version.Length+6)..], "N", out _) && Ready(path));
                if (reusable != null) cache = reusable;
                else
                {
                EnsureClientWritable();
                log("正在准备并校验内置组件 …");
                var staging = Under(parent, version + "-slot-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(staging);
                using var zip = File.OpenRead(CloudPlan.Target(clientRoot,CloudPlan.Component));

                using var archive = new ZipArchive(zip, ZipArchiveMode.Read);

                var expected = manifest.Files.ToDictionary(e => e.Path, StringComparer.OrdinalIgnoreCase);

                var extracted = new HashSet<string>(StringComparer.OrdinalIgnoreCase);

                foreach (var entry in archive.Entries)

                {

                    ct.ThrowIfCancellationRequested();

                    if (!expected.TryGetValue(entry.FullName, out var spec) || entry.Length != spec.Length || !extracted.Add(entry.FullName))

                        throw new InvalidDataException("内置组件包与清单不符。");

                    var target = Under(staging, entry.FullName);

                    Directory.CreateDirectory(System.IO.Path.GetDirectoryName(target)!);

                    await using var input = entry.Open();

                    await using var output = new FileStream(target, FileMode.CreateNew, FileAccess.Write, FileShare.None);

                    await input.CopyToAsync(output, ct);

                }

                if (extracted.Count != expected.Count || !Valid(staging, manifest.Files)) throw new InvalidDataException("内置组件校验失败。");

                cache = staging;
                }
            }
        }

        ct.ThrowIfCancellationRequested();

        if (status != null) status.Step = LaunchStep.Resources;
        await PrepareClientAsync(clientRoot, cache, manifest.Files, log, ct);

        return Under(cache, "runtime");

    }

    private static void EnsureClientWritable()

    {

        if (Wushuang.Launcher.Core.GameInstanceLimit.Default.CountRunning() > 0)

            throw new InvalidOperationException("本次需要更新启动组件或客户端配置，请先退出游戏；已准备好的客户端可以双开。");

    }

    private static async Task PrepareClientAsync(string root, string cache, Entry[] entries, Action<string> log, CancellationToken ct)

    {

        root = System.IO.Path.GetFullPath(root);

        var pak = Under(root, "MMOGame/Config/00000.pak");

        var spec = entries.Single(e => e.Path == "patches/MMOGame/Config/00000.pak");

        var current = Digest(pak);

        var approved = Wushuang.Launcher.Core.SwvenPakApproval.IsApproved(root);

        // This exact deployed revision omitted legacy back equipment. Its

        // approved update receipt must not hide the required display migration.

        var migrateEquipment = (current == "FD926CF9BBC4DB8A9F7B242B08CF53506D7AC249F34E1600DBBFAA308109D081" || current == "FF1C869FD4552D5715D0CC17A95566609C2C023D255CC469B9C0A7AB7F8E83B2" || current == "00C6FACE1840407860A0C592C3C97A9270195B013FBC699689AF26DA7B9537D9" || current == "3876B7937CEF71AA54872FF82B766F5DDE5076A4D1E5A9BC8F8766899E0CAF5B" || current == "786961539D0A1C4389B0E904CF7C0E244E4BD88ABE3194537DDF21734B841F30" || current == "FF4D190E8450AAE130EF70CB8F545312C99E1CB280FDC6EBF0724B01727B8A4C" || current == "1ED19B30594ED4B9BEBE4C45129B99F22050471D304120C99BB228984F4F534B" || current == "EDCCBBFB6ADB067CC68E1600E42481FC28D4DD12192393491C7F2B3A26A1527E" || current == "7E0533BD84574C4CDF870362E3BA08709D0C8B458F277F3196E4470EAD282023" || current == "3FCB56C0AA3F70934A3C5D12EDB3CCD2811945831B1660008BAF26E35DC43488" || current == "A398BFD654DFD9A1BC322439A96F9A2EC7DD13B0CC3CEDD4464A427275913FE2" || current == "B57B0681B7B3B3FCC42BAFE1AFC71BA2876798034FB3B96471277F63A038AB96" || current == "82EF0DF645AB776087CFAA3C3C9D7B303ABD89987DB69CD185433C53F1201896" || current == "D6910DB915F5783F55BE3199AB8EFA3817A2CF1E06DDBF518F3B03E7E88A4E02" || current == "07FE05CBC6652107D4AC293B185F066C72E1726F8471E14676114F87F9A4EA98" || current == "D7DE1DC734E5AB84A1EE34A2AD59B84F85121193BAF63B8C5880D930A4D946A7" || current == "117ED19089516680B79A032EABD810CEDF9E988EF697164A8357A6E9796A2662" || current == "379EF2527E19644C43060410292BAE0330745699B528A9B6C3A1C687BA579BE4" || current == "0332952FE4930B440C569B2BD98A315EAF5922229A9493081A7816F9B4A26B17" || current == "3926B5C7C13358498246534DB74CA674D26996D93639EE5ABBDAE78D9B741F9F" || current == "AB5385ECBB8A18CE337A058E04E6881872B26255EDD18F14F6324A489879B0F9" || current == "081561FF93CB24BFE0582487AE3FA5D6DD5C91FE9B680160B8AA1E618CFAA025") &&

            !current.Equals(spec.Sha256, StringComparison.OrdinalIgnoreCase);

        if (!approved && !migrateEquipment && !current.Equals(spec.Sha256, StringComparison.OrdinalIgnoreCase) && current != OldPak && current != "AF7A2BA69A17DE180A792918D37132A09C815991F13EAFA87E9BF86E4089BF3D" && current != "ED626B5411FBDCFB53F4E24DB4D378536590D514B5AB8429D549AA521C7ED215" && current != "8082AF6956F18AB5156E8BF917D6415270C4DCBF0F7E64F5E8A69D50B289D7A6" && current != "BE42137B1186FCCDD9F4EA2E908CCCBC38989BC227584A5F105233F245D1DA82" && current != "7CE5F6BD7BBF3C41A7A3A6FF2EAFF9EE86CEA8838C3319B4E8C4478482A4D9DB")

        {
            EnsureClientWritable();
            log($"检测到其他配置版本，当前 SHA256={current}，发布版={spec.Sha256}");
            if (MessageBox.Show("检测到不同版本的 MMOGame\\Config\\00000.pak。\\r\\n是否备份该文件并还原为本登录器自带的七职业配置？\\r\\n本地自定义配置将不再生效，其他版本客户端请选择否。".Replace("\\r\\n", Environment.NewLine),
                "修复客户端配置", MessageBoxButtons.YesNo, MessageBoxIcon.Question,
                MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                throw new InvalidDataException("已保留原配置，未执行修复。请确认客户端版本后重试。");
            ct.ThrowIfCancellationRequested();
            Wushuang.Launcher.Core.SwvenPakApproval.VerifyScene(Under(cache, spec.Path));
        }

        var id = Convert.ToHexString(SHA256.HashData(System.Text.Encoding.UTF8.GetBytes(root.ToUpperInvariant())));

        var backups = Under(System.IO.Path.GetDirectoryName(cache)!, "client-backups/" + id);

        Directory.CreateDirectory(backups);

        using (await LockAsync(Under(backups, "bootstrap.lock"), ct))

        {

            ApplyVerifiedMemberGroup(root, cache, backups, entries, SunwearPatches,
                "MMOGame/CookedPC/00047.pak", "夏日时装独立模型", log, ct, requireKnown: true);
            ApplyVerifiedMemberGroup(root, cache, backups, entries, SeasidePatches,
                "MMOGame/CookedPC/00035.pak", "夏日时装与流波履", log, ct, requireKnown: true);
            ApplyVerifiedMemberGroup(root, cache, backups, entries, ShirtPatches,
                "MMOGame/CookedPC/00035.pak", "海屿衫外观资源", log, ct, requireKnown: true);
            ApplyVerifiedMemberGroup(root, cache, backups, entries, CouturePatches,
                "MMOGame/CookedPC/00035.pak", "七职业头饰和时装模型", log, ct, requireKnown: true);
            ApplyVerifiedMemberGroup(root, cache, backups, entries, MountAvatarPatches,

                "MMOGame/CookedPC/00045.pak", "旧坐骑原版外观绑定", log, ct, requireKnown: true);

            ApplyVerifiedMemberGroup(root, cache, backups, entries, NativeSkillPatches,
                "MMOGame/CookedPC/00042.pak", "技能面板原生强化页", log, ct, requireKnown: true);
            ApplyVerifiedMemberGroup(root, cache, backups, entries, ExplosionSwordPatches,
                "MMOGame/CookedPC/00041.pak", "爆炎剑诀及铭文挥刀特效", log, ct, requireKnown: true);
            ApplyVerifiedMemberGroup(root, cache, backups, entries, MountIconPatches,

                "MMOGame/CookedPC/00041.pak", "旧坐骑原版图标", log, ct, requireKnown: true);

            ApplyVerifiedMemberGroup(root, cache, backups, entries, PrivilegeTextPatches,

                "MMOGame/Localization/00000.pak", "特权有效期文案", log, ct, requireKnown: true);

            ApplyVerifiedMemberGroup(root, cache, backups, entries, PrivilegeCardPatches,

                "MMOGame/CookedPC/00042.pak", "特权期限显示", log, ct, requireKnown: true);

            ApplyVerifiedMemberGroup(root, cache, backups, entries, AttributeDisplayPatches,
                "MMOGame/CookedPC/00042.pak", "角色未开启属性显示", log, ct, requireKnown: true);

            ApplyVerifiedMemberGroup(root, cache, backups, entries, MinimapLayoutPatches,
                "MMOGame/CookedPC/00042.pak", "小地图鸿运留白与任务栏布局", log, ct, requireKnown: true);

            var mountArchive = Under(root, "MMOGame/CookedPC/00040.pak");
            if (!ApplyRoadLevel(mountArchive,backups,ct))
                ApplyVerifiedMemberGroup(root, cache, backups, entries, MountModelPatches,

                "MMOGame/CookedPC/00040.pak", "坐骑外观资源", log, ct, requireKnown: true);

            if ((!approved || migrateEquipment) && !current.Equals(spec.Sha256, StringComparison.OrdinalIgnoreCase))

            {

                EnsureClientWritable();

                var backup = Under(backups, "00000." + current + ".pak");

                if (!File.Exists(backup)) File.Copy(pak, backup);

                if (Digest(backup) != current) throw new IOException("客户端配置备份校验失败。");

                var temporary = pak + ".bootstrap-" + Guid.NewGuid().ToString("N");

                File.Copy(Under(cache, spec.Path), temporary);

                if (!Digest(temporary).Equals(spec.Sha256, StringComparison.OrdinalIgnoreCase) || Digest(pak) != current)

                    throw new IOException("客户端配置发生并发变化，请退出游戏后重试。");

                File.Move(temporary, pak, true);

                log("已还原匹配配置，原文件备份在 " + backup);

            }

            var mall = entries.SingleOrDefault(e => e.Path == MallPatch);

            if (mall is not null)

                ApplyMemberPatch(root, cache, backups, mall, MallArchive, MallMember, StockMall, "珍宝商城默认页", log, ct);

            var guildChat = entries.SingleOrDefault(e => e.Path == "patches/guild-chat.entry");

            if (guildChat is not null)

                ApplyMemberPatch(root, cache, backups, guildChat, "MMOGame/CookedPC/00042.pak",

                    @"MMOContent\08.UI\UI_ChatWidget.upk", "28A31A1C4B34C88AE9DE0191D4E1511D521C7E009FEA5D5992064984DA5B23D3",

                    "行会与战盟频道", log, ct);

            var wingNpc = entries.SingleOrDefault(e => e.Path == "patches/first-wing-npc.entry");

            if (wingNpc is not null)

                ApplyMemberPatch(root, cache, backups, wingNpc, "MMOGame/CookedPC/00016.pak",

                    @"MapsGlobalInfo\MirPb01.npc", "C597CDAE2C4D2BF71D88F2EFFD0B1938C7E141D798A86E3EFD2E7F091D1282F7",

                    "首翼任务NPC导航", log, ct);

            ApplySorcererHitPatches(root, cache, backups, entries, log, ct);

            ApplyVerifiedMemberGroup(root, cache, backups, entries, SorcererAnimationPatches,

                "MMOGame/CookedPC/00025.pak", "妖术弹空手动作资源", log, ct);

            var ip = Under(root, "MMOGame/Config/IP.ini");

            if (!File.Exists(ip))

            {

                EnsureClientWritable();

                var temporary = ip + ".bootstrap-" + Guid.NewGuid().ToString("N");

                File.Copy(Under(cache, "defaults/IP.ini"), temporary);

                File.Move(temporary, ip, false);

                log("已生成首次启动所需的客户端入口配置。");

            }

        }

    }



    private static void ApplySorcererHitPatches(string root, string cache, string backups,

        Entry[] entries, Action<string> log, CancellationToken ct)

        => ApplyVerifiedMemberGroup(root, cache, backups, entries, SorcererHitPatches,

            "MMOGame/CookedPC/00041.pak", "妖师及召唤物受击资源", log, ct);



    private static void ApplyVerifiedMemberGroup(string root, string cache, string backups,

        Entry[] entries, (string Path, string Member, string Stock)[] group,

        string relativeArchive, string description, Action<string> log, CancellationToken ct, bool requireKnown = false)

    {

        var selected = group.Select(p => (Spec: entries.SingleOrDefault(e => e.Path == p.Path), p.Member, p.Stock)).ToArray();

        if (selected.All(p => p.Spec is null)) { if(requireKnown) throw new InvalidDataException(description + "组件缺失。"); return; }

        if (selected.Any(p => p.Spec is null)) throw new InvalidDataException(description + "组件不完整。");

        var archivePath = Under(root, relativeArchive);

        if ((File.GetAttributes(archivePath) & FileAttributes.ReparsePoint) != 0 ||

            (File.GetAttributes(System.IO.Path.GetDirectoryName(archivePath)!) & FileAttributes.ReparsePoint) != 0)

            throw new InvalidDataException("妖师资源包路径经过链接。");

        string ReadHash(Wushuang.Launcher.Core.SwvenPakArchive archive, string member)

        {

            var value = archive.Read(member);

            return value is null ? "" : Convert.ToHexString(SHA256.HashData(value));

        }

        var pending = new List<(Entry Spec, string Member, string Stock)>();

        using (var archive = new Wushuang.Launcher.Core.SwvenPakArchive(archivePath))

        {

            foreach (var item in selected)

            {

                var hash = ReadHash(archive, item.Member);

                if (hash == item.Spec!.Sha256) continue;

                if (!item.Stock.Split('|').Contains(hash, StringComparer.OrdinalIgnoreCase))

                {

                    if(requireKnown) throw new InvalidDataException(description + "版本不匹配，请使用对应客户端。");

                    log(description + "含有未知修改，保留当前整套资源。");

                    return;

                }

                pending.Add((item.Spec, item.Member, item.Stock));

            }

        }

        if (pending.Count == 0) return;

        EnsureClientWritable();

        ct.ThrowIfCancellationRequested();

        var before = Digest(archivePath);

        var backup = Under(backups, System.IO.Path.GetFileNameWithoutExtension(relativeArchive) + "." + before + ".pak");

        if (!File.Exists(backup)) File.Copy(archivePath, backup);

        if (Digest(backup) != before) throw new IOException("妖师资源备份校验失败。");

        var temporary = archivePath + ".members-" + Guid.NewGuid().ToString("N");

        try

        {

            File.Copy(backup, temporary);

            using (var archive = new Wushuang.Launcher.Core.SwvenPakArchive(temporary, true))

                foreach (var item in pending) archive.Put(item.Member, File.ReadAllBytes(Under(cache, item.Spec.Path)));

            using (var archive = new Wushuang.Launcher.Core.SwvenPakArchive(temporary))

                foreach (var item in selected)

                    if (ReadHash(archive, item.Member) != item.Spec!.Sha256) throw new IOException("妖师资源写入校验失败。");

            if (Digest(archivePath) != before) throw new IOException("妖师资源包发生并发变化。");

            ct.ThrowIfCancellationRequested();

            File.Move(temporary, archivePath, true);

            log("已成套更新" + description + "，原资源包已备份。");

        }

        finally { if (File.Exists(temporary)) File.Delete(temporary); }

    }



    private static void ApplyMemberPatch(string root, string cache, string backups, Entry patch,

        string archivePath, string memberName, string stockHash, string description, Action<string> log, CancellationToken ct)

    {

        var pak = Under(root, archivePath);

        if (!File.Exists(pak))

            throw new FileNotFoundException("客户端缺少资源包：" + description, pak);

        if ((File.GetAttributes(pak) & FileAttributes.ReparsePoint) != 0 ||

            (File.GetAttributes(System.IO.Path.GetDirectoryName(pak)!) & FileAttributes.ReparsePoint) != 0)

            throw new InvalidDataException("资源包路径经过链接：" + description);



        string HashMember(string file)

        {

            using var archive = new Wushuang.Launcher.Core.SwvenPakArchive(file);

            var member = archive.Read(memberName);

            return member is null ? "" : Convert.ToHexString(SHA256.HashData(member));

        }



        var current = HashMember(pak);

        if (current == patch.Sha256) return;

        if (current != stockHash)

        {

            log(description + "资源版本与内置补丁不匹配，保留当前资源。");

            return;

        }



        EnsureClientWritable();

        ct.ThrowIfCancellationRequested();

        var before = Digest(pak);

        var backup = Under(backups, System.IO.Path.GetFileNameWithoutExtension(archivePath) + "." + before + ".pak");

        if (!File.Exists(backup)) File.Copy(pak, backup);

        if (Digest(backup) != before || HashMember(backup) != stockHash)

            throw new IOException("资源备份校验失败：" + description);

        var temporary = pak + ".member-" + Guid.NewGuid().ToString("N");

        try

        {

            File.Copy(backup, temporary);

            var data = File.ReadAllBytes(Under(cache, patch.Path));

            using (var archive = new Wushuang.Launcher.Core.SwvenPakArchive(temporary, true))

                archive.Put(memberName, data);

            if (HashMember(temporary) != patch.Sha256 || Digest(pak) != before)

                throw new IOException("资源校验失败或文件发生并发修改：" + description);

            ct.ThrowIfCancellationRequested();

            File.Move(temporary, pak, true);

            log("已更新" + description + "，原资源包已备份。");

        }

        finally

        {

            if (File.Exists(temporary)) File.Delete(temporary);

        }

    }

}



