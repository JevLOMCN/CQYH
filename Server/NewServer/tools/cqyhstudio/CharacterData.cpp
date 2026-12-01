#include "CharacterData.h"

#include <cstring>

namespace CQYHStudio {

    using namespace System::IO;
    using namespace System::IO::Compression;
    using namespace System::Text;
    using namespace System::Globalization;

    // ---------------------------------------------------------------------------
    // GameTables
    // ---------------------------------------------------------------------------


    void GameTables::LoadTable(String^ path, String^ idColumn, array<String^>^ valueColumns, Dictionary<int, array<String^>^>^ into)
    {
        if (!File::Exists(path)) return;
        int idIndex = -1;
        array<int>^ valueIndex = gcnew array<int>(valueColumns->Length);
        bool header = true;
        int rowNumber = 0;
        for each (String^ line in File::ReadLines(path, Encoding::UTF8))
        {
            ++rowNumber;
            array<String^>^ cells = line->Split(L'\t');
            if (header)
            {
                header = false;
                for (int i = 0; i < cells->Length; ++i)
                {
                    String^ name = cells[i]->Trim();
                    if (String::Equals(name, idColumn)) idIndex = i;
                    for (int v = 0; v < valueColumns->Length; ++v)
                    {
                        if (String::Equals(name, valueColumns[v])) valueIndex[v] = i + 1;   // +1: 0 means "not found"
                    }
                }
                if (idIndex < 0) return;
                continue;
            }
            if (rowNumber <= 3 && rowNumber > 1) continue;   // the 2nd and 3rd lines of these tables are type / scope rows
            int id = 0;
            if (idIndex >= cells->Length || !Int32::TryParse(cells[idIndex]->Trim(), NumberStyles::Integer, CultureInfo::InvariantCulture, id)) continue;
            array<String^>^ values = gcnew array<String^>(valueColumns->Length);
            for (int v = 0; v < values->Length; ++v)
            {
                int at = valueIndex[v] - 1;
                values[v] = (at >= 0 && at < cells->Length) ? cells[at]->Trim() : String::Empty;
            }
            into[id] = values;
        }
    }

    void GameTables::EnsureLoaded(String^ settingDir)
    {
        System::Threading::Monitor::Enter(s_lock);
        try
        {
            if (s_items != nullptr && String::Equals(s_dir, settingDir)) return;

            Dictionary<int, array<String^>^>^ items = gcnew Dictionary<int, array<String^>^>();
            Dictionary<int, array<String^>^>^ spells = gcnew Dictionary<int, array<String^>^>();
            Dictionary<int, array<String^>^>^ quests = gcnew Dictionary<int, array<String^>^>();
            Dictionary<int, array<String^>^>^ scenes = gcnew Dictionary<int, array<String^>^>();
            try
            {
                LoadTable(Path::Combine(settingDir, "item.txt"), "ID", gcnew array<String^> { "Name", "Type", "DurType" }, items);
                // Equipment is a separate table; its SubType (weapon, chest armor, ring ...) is the useful "type".
                LoadTable(Path::Combine(settingDir, "item_armor.txt"), "ID", gcnew array<String^> { "Name", "SubType", "DurType" }, items);
                LoadTable(Path::Combine(settingDir, "spell.txt"), "SpellCommonAttribute.ID", gcnew array<String^> { "ClientCommonAttribute.AbilityName" }, spells);
                String^ questFile = Path::Combine(settingDir, "quest.txt");
                if (!File::Exists(questFile)) questFile = Path::Combine(Path::GetDirectoryName(settingDir), "quest.txt");   // lives one level up
                LoadTable(questFile, "QuestTempID", gcnew array<String^> { "QuestName" }, quests);
                LoadTable(Path::Combine(settingDir, "scene.txt"), "SceneID", gcnew array<String^> { "MapDisplayName" }, scenes);
            }
            catch (Exception^)
            {
                // a table that cannot be read just leaves its names out
            }

            s_items = items;
            s_spells = gcnew Dictionary<int, String^>();
            for each (KeyValuePair<int, array<String^>^> kv in spells) s_spells[kv.Key] = kv.Value[0];
            s_quests = gcnew Dictionary<int, String^>();
            for each (KeyValuePair<int, array<String^>^> kv in quests) s_quests[kv.Key] = kv.Value[0];
            s_scenes = gcnew Dictionary<int, String^>();
            for each (KeyValuePair<int, array<String^>^> kv in scenes) s_scenes[kv.Key] = kv.Value[0];
            s_dir = settingDir;
        }
        finally
        {
            System::Threading::Monitor::Exit(s_lock);
        }
    }

    String^ GameTables::ItemName(int id)
    {
        array<String^>^ row;
        if (s_items != nullptr && s_items->TryGetValue(id, row) && row[0]->Length > 0) return row[0];
        return "(item " + id.ToString() + ")";
    }

    String^ GameTables::ItemType(int id)
    {
        array<String^>^ row;
        if (s_items != nullptr && s_items->TryGetValue(id, row))
        {
            String^ type = row[1];
            if (type->StartsWith("ITEMSUBTYPE_EQUIP_")) return type->Substring(18);
            return type->StartsWith("ITEMTYPE_") ? type->Substring(9) : type;
        }
        return String::Empty;
    }

    bool GameTables::ItemIsStack(int id)
    {
        array<String^>^ row;
        return s_items != nullptr && s_items->TryGetValue(id, row) && String::Equals(row[2], "DURTYPE_STACK");
    }

    String^ GameTables::SpellName(int id)
    {
        String^ name;
        if (s_spells != nullptr && s_spells->TryGetValue(id, name) && name->Length > 0) return name;
        return "(skill " + id.ToString() + ")";
    }

    String^ GameTables::QuestName(int id)
    {
        String^ name;
        if (s_quests != nullptr && s_quests->TryGetValue(id, name) && name->Length > 0) return name;
        return "(quest " + id.ToString() + ")";
    }

    String^ GameTables::SceneName(int id)
    {
        String^ name;
        if (s_scenes != nullptr && s_scenes->TryGetValue(id, name) && name->Length > 0) return name;
        return String::Empty;
    }

    // ---------------------------------------------------------------------------
    // blob helpers
    // ---------------------------------------------------------------------------

    namespace {
        int      I32(array<unsigned char>^ b, int o) { return BitConverter::ToInt32(b, o); }
        unsigned U32(array<unsigned char>^ b, int o) { return BitConverter::ToUInt32(b, o); }
        int      U16(array<unsigned char>^ b, int o) { return BitConverter::ToUInt16(b, o); }
        long long I64(array<unsigned char>^ b, int o) { return BitConverter::ToInt64(b, o); }

        void Need(array<unsigned char>^ b, int offset, int length, String^ what)
        {
            if (offset < 0 || length < 0 || offset + length > b->Length)
                throw gcnew InvalidDataException("The " + what + " data is shorter than expected (corrupt or a different version).");
        }

        String^ CString(array<unsigned char>^ b, int offset, int maxLength)
        {
            int length = 0;
            while (length < maxLength && b[offset + length] != 0) ++length;
            return Encoding::UTF8->GetString(b, offset, length);
        }

        String^ UnixText(unsigned seconds)
        {
            if (seconds == 0) return String::Empty;
            return (gcnew DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind::Utc))->AddSeconds((double)seconds).ToLocalTime().ToString("yyyy-MM-dd HH:mm:ss");
        }

        // One decoded entry of the item buffer (ItemInfo::Load_v3).
        ref class ParsedItem {
        public:
            long long Guid;  int Template;  int Con;  int Slot;  int Cur;  int Max;  int Bind;
            unsigned Bits;
            int Luck;  int LevelupTimes;  int LevelPhy;  int LevelMag;  int LevelTao;
            unsigned Sockets;  unsigned RoleId;  unsigned CostMoney;
            array<int>^ Random;  array<int>^ Rune;  array<int>^ Soul;
            ParsedItem() { Random = gcnew array<int>(4); Rune = gcnew array<int>(6); Soul = gcnew array<int>(3); }
        };

        int ParseItem(array<unsigned char>^ b, int o, ParsedItem^ it)
        {
            int p = o;
            Need(b, p, 1, "item");
            int version = b[p++];
            if (version != 3) throw gcnew InvalidDataException("An item uses format version " + version.ToString() + "; only version 3 is understood.");
            Need(b, p, 8 + 4 + 1 + 1 + 4 + 4 + 1 + 4, "item");
            it->Guid = I64(b, p);          p += 8;
            it->Template = I32(b, p);      p += 4;
            it->Con = b[p++];
            it->Slot = b[p++];
            it->Cur = I32(b, p);           p += 4;
            it->Max = I32(b, p);           p += 4;
            it->Bind = b[p++];
            it->Bits = U32(b, p);          p += 4;
            unsigned f = it->Bits;
            if (f & 0x1) p += 1;                                            // identified
            for (int i = 0; i < 4; ++i) if (f & (0x2u << i)) { it->Random[i] = U16(b, p); p += 2; }
            for (int i = 0; i < 6; ++i) if (f & (0x20u << i)) { it->Rune[i] = U16(b, p); p += 2; }
            if (f & 0x800) { it->Luck = (signed char)b[p]; p += 1; }
            if (f & 0x1000) { it->LevelupTimes = b[p]; it->LevelPhy = b[p + 1]; it->LevelMag = b[p + 2]; it->LevelTao = b[p + 3]; p += 6; }
            if (f & 0x2000) { it->Sockets = U32(b, p); p += 4; }
            for (int i = 0; i < 3; ++i) if (f & (0x4000u << i)) { it->Soul[i] = I32(b, p); p += 4; }
            if (f & 0x20000) { it->RoleId = U32(b, p); p += 4; }
            if (f & 0x40000) { it->CostMoney = U32(b, p); p += 4; }
            return p - o;
        }

        array<String^>^ EquipSlotNames()
        {
            return gcnew array<String^> { "Main hand", "Body", "Back", "Head", "Shoulder", "Arm", "Waist", "Foot",
                                          "Neck", "Ring (left)", "Ring (right)", "Bracelet (left)", "Bracelet (right)" };
        }

        array<String^>^ ContainerNames()
        {
            return gcnew array<String^> { "Equipment", "Bag", "Storage", "Hero equipment", "Hero bag", "Deposit", "Recovery", "Resource bag" };
        }

        array<String^>^ CurrencyNames()
        {
            return gcnew array<String^> { "Bound gold", "Gold", "Arena coins", "Ingots", "Fatigue", "Soul", "Mentor points",
                                          "Arcane qi", "Battlefield points", "Guild contribution", "Cultivation points",
                                          "Virtue points", "Arena points", "Achievement points" };
        }

        String^ ItemDetails(ParsedItem^ it, int refine)
        {
            List<String^>^ parts = gcnew List<String^>();
            if (refine > 0) parts->Add("Refine +" + refine.ToString());
            if (it->Luck != 0) parts->Add("Luck " + (it->Luck > 0 ? "+" : "") + it->Luck.ToString());
            if (it->LevelupTimes > 0)
                parts->Add("Upgraded x" + it->LevelupTimes.ToString() + " (ATK " + it->LevelPhy.ToString() + ", MAG " + it->LevelMag.ToString() + ", TAO " + it->LevelTao.ToString() + ")");
            for each (int id in it->Random) if (id != 0) parts->Add("Attr " + id.ToString());
            for each (int id in it->Rune)   if (id != 0) parts->Add("Inscription " + id.ToString());
            for each (int id in it->Soul)   if (id != 0) parts->Add("Soul " + GameTables::ItemName(id));
            if (it->RoleId != 0) parts->Add("Signed by role " + it->RoleId.ToString());
            return String::Join(", ", parts);
        }

        void AddRow(DataTable^ t, ... array<Object^>^ values)
        {
            t->Rows->Add(values);
        }
    }

    String^ CharacterDetail::ClassNameOf(int classId)
    {
        array<String^>^ names = gcnew array<String^> { "Warrior", "Mage", "Rogue", "Archer", "Taoist", "Lancer", "Demon" };
        return (classId >= 0 && classId < names->Length) ? names[classId] : ("Class " + classId.ToString());
    }

    void CharacterDetail::AddItemColumns(DataTable^ table, bool withContainer)
    {
        if (withContainer) table->Columns->Add("Container", String::typeid);
        table->Columns->Add("Slot", String::typeid);
        table->Columns->Add("Item", String::typeid);
        table->Columns->Add("Item ID", Int64::typeid);
        table->Columns->Add("Unique ID", UInt64::typeid);   // per-instance GUID (ItemInfo::m_llGuid), for tracking one item
        table->Columns->Add("Type", String::typeid);
        table->Columns->Add("Qty / Durability", String::typeid);
        table->Columns->Add("Bound", String::typeid);
        table->Columns->Add("Details", String::typeid);
    }

    // ---------------------------------------------------------------------------
    // the parser
    // ---------------------------------------------------------------------------

    CharacterDetail^ CharacterDetail::Parse(int roleId, String^ roleName, String^ account, String^ createTime,
                                            String^ loginTime, array<unsigned char>^ roleData)
    {
        if (roleData == nullptr || roleData->Length < 3) throw gcnew InvalidDataException("This character has no RoleData.");

        // zlib stream: 2 header bytes, then deflate.
        MemoryStream^ source = gcnew MemoryStream(roleData, 2, roleData->Length - 2);
        MemoryStream^ unpacked = gcnew MemoryStream();
        DeflateStream^ inflate = gcnew DeflateStream(source, CompressionMode::Decompress);
        try { inflate->CopyTo(unpacked); }
        catch (InvalidDataException^) { throw gcnew InvalidDataException("RoleData could not be decompressed."); }
        array<unsigned char>^ u = unpacked->ToArray();

        const int kBlocks = 30;
        const int kHeader = 16 + kBlocks * 9;
        Need(u, 0, kHeader, "role");
        int version = (int)U32(u, 8);
        if (version != 3) throw gcnew InvalidDataException("RoleData version " + version.ToString() + " is not supported (expected 3).");

        array<int>^ blockStart = gcnew array<int>(kBlocks);
        array<int>^ blockSize = gcnew array<int>(kBlocks);
        for (int i = 0; i < kBlocks; ++i)
        {
            int type = u[16 + i * 9];
            if (type >= kBlocks) continue;
            blockSize[type] = (int)U32(u, 16 + i * 9 + 1);
            blockStart[type] = kHeader + (int)U32(u, 16 + i * 9 + 5);
            Need(u, blockStart[type], blockSize[type], "block " + type.ToString());
        }
        const int rbtBase = 0, rbtSpell = 1, rbtItem = 3, rbtQuest = 4, rbtSpellSlot = 6, rbtTitle = 10, rbtMisc = 21;

        CharacterDetail^ d = gcnew CharacterDetail();
        d->RoleId = roleId;
        d->Name = roleName;
        d->Account = account;

        // ---- base ----
        Need(u, blockStart[rbtBase], 188, "base");
        int b = blockStart[rbtBase];
        int classId = u[b + 78];
        int sex = u[b + 79];
        d->Level = u[b + 84];
        d->ClassName = ClassNameOf(classId);
        d->Guild = CString(u, b + 163, 25);
        int sceneId = I32(u, b + 86);
        int posX = I32(u, b + 94), posY = I32(u, b + 98), posZ = I32(u, b + 102);
        unsigned saveTime = U32(u, b + 12);

        // ---- misc ----
        int mb = blockStart[rbtMisc];
        Need(u, mb, 70, "misc");
        long long exp = I32(u, mb);
        unsigned pkValue = U32(u, mb + 24);
        int hp = I32(u, mb + 44), mp = I32(u, mb + 48);
        int pkMode = u[mb + 68], gmLevel = u[mb + 69];

        // ---- items ----
        int ib = blockStart[rbtItem];
        Need(u, ib, 403, "item");
        array<long long>^ money = gcnew array<long long>(14);
        for (int i = 0; i < 14; ++i) money[i] = I64(u, ib + 26 + i * 8);
        int bagSize = u[ib + 367], bankSize = u[ib + 368];
        int itemCount = (int)U32(u, ib + 395), itemBytes = (int)U32(u, ib + 399);
        if (403 + itemBytes != blockSize[rbtItem]) throw gcnew InvalidDataException("The item block length does not match its item buffer.");
        array<int>^ refine = gcnew array<int>(13);
        for (int i = 0; i < 13; ++i) refine[i] = U16(u, ib + i * 2);

        d->Equipment = gcnew DataTable("Equipment");   AddItemColumns(d->Equipment, false);
        d->Bag       = gcnew DataTable("Bag");         AddItemColumns(d->Bag, false);
        d->Storage   = gcnew DataTable("Storage");     AddItemColumns(d->Storage, false);
        d->OtherItems = gcnew DataTable("Other");      AddItemColumns(d->OtherItems, true);
        array<String^>^ slotNames = EquipSlotNames();
        array<String^>^ containers = ContainerNames();

        int p = ib + 403;
        for (int n = 0; n < itemCount; ++n)
        {
            ParsedItem^ it = gcnew ParsedItem();
            p += ParseItem(u, p, it);

            bool stack = GameTables::ItemIsStack(it->Template);
            String^ qty = stack ? it->Cur.ToString("N0") : (it->Max > 0 ? (it->Cur.ToString() + " / " + it->Max.ToString()) : String::Empty);
            bool equip = (it->Con == 0 || it->Con == 3);
            String^ slot = (equip && it->Slot < slotNames->Length) ? slotNames[it->Slot] : ("Slot " + (it->Slot + 1).ToString());
            int refineLevel = (it->Con == 0 && it->Slot < 13) ? refine[it->Slot] : 0;
            String^ details = ItemDetails(it, refineLevel);
            String^ bound = it->Bind > 0 ? gcnew String("Yes") : String::Empty;

            if (it->Con == 0 || it->Con == 1 || it->Con == 2)
            {
                DataTable^ target = (it->Con == 0) ? d->Equipment : (it->Con == 1 ? d->Bag : d->Storage);
                AddRow(target, slot, GameTables::ItemName(it->Template), (long long)it->Template, (unsigned long long)it->Guid, GameTables::ItemType(it->Template), qty, bound, details);
            }
            else
            {
                String^ container = (it->Con == 100) ? gcnew String("Weapon upgrade")
                                  : ((it->Con < containers->Length) ? containers[it->Con] : ("Container " + it->Con.ToString()));
                AddRow(d->OtherItems, container, slot, GameTables::ItemName(it->Template), (long long)it->Template, (unsigned long long)it->Guid, GameTables::ItemType(it->Template), qty, bound, details);
            }
        }
        if (p - (ib + 403) != itemBytes) throw gcnew InvalidDataException("The item buffer was not consumed exactly.");

        // ---- currencies ----
        d->Currencies = gcnew DataTable("Currencies");
        d->Currencies->Columns->Add("Currency", String::typeid);
        d->Currencies->Columns->Add("Amount", Int64::typeid);
        d->Currencies->Columns->Add("Earned today", Int64::typeid);
        d->Currencies->Columns->Add("Used today", Int64::typeid);
        array<String^>^ currencyNames = CurrencyNames();
        for (int i = 0; i < 14; ++i)
        {
            AddRow(d->Currencies, currencyNames[i], money[i], (long long)I32(u, ib + 26 + 112 + i * 4), (long long)I32(u, ib + 26 + 112 + 56 + i * 4));
        }

        // ---- skills ----
        d->Skills = gcnew DataTable("Skills");
        d->Skills->Columns->Add("Skill ID", Int64::typeid);
        d->Skills->Columns->Add("Skill", String::typeid);
        d->Skills->Columns->Add("Level", Int64::typeid);
        d->Skills->Columns->Add("Points", Int64::typeid);
        for (int i = 0; i + 5 <= blockSize[rbtSpell]; i += 5)
        {
            int at = blockStart[rbtSpell] + i;
            int id = U16(u, at);
            AddRow(d->Skills, (long long)id, GameTables::SpellName(id), (long long)u[at + 2], (long long)U16(u, at + 3));
        }
        d->Hotbar = gcnew DataTable("Hotbar");
        d->Hotbar->Columns->Add("Slot", Int64::typeid);
        d->Hotbar->Columns->Add("Skill", String::typeid);
        d->Hotbar->Columns->Add("Locked", String::typeid);
        for (int i = 0; i + 5 <= blockSize[rbtSpellSlot]; i += 5)
        {
            int at = blockStart[rbtSpellSlot] + i;
            int id = U16(u, at + 3);
            if (id == 0) continue;
            AddRow(d->Hotbar, (long long)(u[at] + 1), GameTables::SpellName(id), u[at + 2] ? gcnew String("Yes") : String::Empty);
        }

        // ---- quests ----
        int qb = blockStart[rbtQuest];
        const int kQuestFixed = 1091, kAcceptedSize = 64;
        Need(u, qb, kQuestFixed, "quest");
        int accepted = u[qb + 516];
        if (blockSize[rbtQuest] != kQuestFixed + accepted * kAcceptedSize) throw gcnew InvalidDataException("The quest block length does not match its accepted quest count.");

        d->AcceptedQuests = gcnew DataTable("Accepted");
        d->AcceptedQuests->Columns->Add("Quest ID", Int64::typeid);
        d->AcceptedQuests->Columns->Add("Quest", String::typeid);
        d->AcceptedQuests->Columns->Add("Accepted", String::typeid);
        d->AcceptedQuests->Columns->Add("Progress", String::typeid);
        for (int i = 0; i < accepted; ++i)
        {
            int at = qb + kQuestFixed + i * kAcceptedSize;
            int id = I32(u, at);
            List<String^>^ progress = gcnew List<String^>();
            for (int k = 0; k < 4; ++k) if (u[at + 12 + k] != 0) progress->Add("kill " + (k + 1).ToString() + ": " + u[at + 12 + k].ToString());
            for (int k = 0; k < 4; ++k) if (u[at + 8 + k] != 0)  progress->Add("doodad " + (k + 1).ToString() + ": " + u[at + 8 + k].ToString());
            for (int k = 0; k < 4; ++k) if (I32(u, at + 16 + k * 4) != 0) progress->Add("var " + (k + 1).ToString() + ": " + I32(u, at + 16 + k * 4).ToString());
            for (int k = 0; k < 4; ++k) if (I32(u, at + 48 + k * 4) != 0) progress->Add("items " + (k + 1).ToString() + ": " + I32(u, at + 48 + k * 4).ToString());
            AddRow(d->AcceptedQuests, (long long)id, GameTables::QuestName(id), UnixText(U32(u, at + 4)), String::Join(", ", progress));
        }
        d->CompletedQuests = gcnew DataTable("Completed");
        d->CompletedQuests->Columns->Add("Quest ID", Int64::typeid);
        d->CompletedQuests->Columns->Add("Quest", String::typeid);
        for (int id = 0; id < 2048; ++id)
        {
            if (u[qb + id / 8] & (1 << (id % 8))) AddRow(d->CompletedQuests, (long long)id, GameTables::QuestName(id));
        }

        // ---- titles ----
        int titleCount = 0;
        if (blockSize[rbtTitle] >= 2) titleCount = (signed char)u[blockStart[rbtTitle]];

        // ---- overview ----
        d->Overview = gcnew DataTable("Overview");
        d->Overview->Columns->Add("Field", String::typeid);
        d->Overview->Columns->Add("Value", String::typeid);
        String^ sceneName = GameTables::SceneName(sceneId);
        AddRow(d->Overview, "Name", roleName);
        AddRow(d->Overview, "Role ID", roleId.ToString());
        AddRow(d->Overview, "Account", account);
        AddRow(d->Overview, "Class", d->ClassName);
        AddRow(d->Overview, "Sex", sex == 2 ? gcnew String("Female") : (sex == 1 ? gcnew String("Male") : sex.ToString()));
        AddRow(d->Overview, "Level", d->Level.ToString());
        AddRow(d->Overview, "Experience", exp.ToString("N0"));
        AddRow(d->Overview, "Guild", d->Guild->Length > 0 ? d->Guild : gcnew String("(none)"));
        AddRow(d->Overview, "HP / MP (saved)", hp.ToString("N0") + " / " + mp.ToString("N0"));
        AddRow(d->Overview, "Map", (sceneName->Length > 0 ? sceneName + " " : String::Empty) + "(scene " + sceneId.ToString() + ")");
        AddRow(d->Overview, "Position", "X " + (posX / 65536).ToString() + ", Y " + (posY / 65536).ToString() + ", Z " + (posZ / 65536).ToString());
        AddRow(d->Overview, "PK value / mode", pkValue.ToString() + " / " + pkMode.ToString());
        AddRow(d->Overview, "GM level", gmLevel.ToString());
        AddRow(d->Overview, "Created", createTime);
        AddRow(d->Overview, "Last login", loginTime);
        AddRow(d->Overview, "Last saved", UnixText(saveTime));
        AddRow(d->Overview, "Bag / storage slots", bagSize.ToString() + " / " + bankSize.ToString());
        AddRow(d->Overview, "Items", itemCount.ToString());
        AddRow(d->Overview, "Skills learned", d->Skills->Rows->Count.ToString());
        AddRow(d->Overview, "Quests accepted / completed", d->AcceptedQuests->Rows->Count.ToString() + " / " + d->CompletedQuests->Rows->Count.ToString());
        AddRow(d->Overview, "Titles", titleCount.ToString());
        return d;
    }
}