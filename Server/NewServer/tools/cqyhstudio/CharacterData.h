#pragma once

// =============================================================================
// CQYHStudio - CharacterData
//
// Decodes a character's role.RoleData blob (zlib-compressed ROLE_DB_DATA, version 3, see
// Server\Common\define\role_db_def_v_3.h) into tables for the character window:
//   overview, currencies, skills + hotbar, equipment / bag / storage / other items, quests.
// Item, skill, quest and map names come from the tab-separated tables the server itself loads
// (NewServer\bin\commonconfig\setting\item.txt, spell.txt, quest.txt, scene.txt).
// Everything here is blocking and free of WPF objects: call it from a worker thread.
// =============================================================================

namespace CQYHStudio {

    using namespace System;
    using namespace System::Collections::Generic;
    using namespace System::Data;

    // Name lookups over the server's setting tables. Loaded once per folder and cached.
    public ref class GameTables {
    public:
        // `settingDir` = <ServersPath>\commonconfig\setting. Missing files just mean "no names".
        static void EnsureLoaded(String^ settingDir);

        static String^ ItemName(int id);
        static String^ ItemType(int id);        // "USABLE", "WEAPON" ... (ITEMTYPE_ prefix removed)
        static bool    ItemIsStack(int id);     // DURTYPE_STACK: the "durability" field is a quantity
        static String^ SpellName(int id);
        static String^ QuestName(int id);
        static String^ SceneName(int id);

    private:
        static Object^ s_lock = gcnew Object();
        static String^ s_dir;
        static Dictionary<int, array<String^>^>^ s_items;   // id -> { name, type, durType }
        static Dictionary<int, String^>^ s_spells;
        static Dictionary<int, String^>^ s_quests;
        static Dictionary<int, String^>^ s_scenes;
        static void LoadTable(String^ path, String^ idColumn, array<String^>^ valueColumns, Dictionary<int, array<String^>^>^ into);
    };

    public ref class CharacterDetail {
    public:
        String^ Name;
        String^ Account;
        String^ ClassName;
        String^ Guild;
        int     Level;
        int     RoleId;

        DataTable^ Overview;       // Field, Value
        DataTable^ Currencies;     // Currency, Amount, Earned today, Used today
        DataTable^ Skills;         // Skill ID, Skill, Level, Points
        DataTable^ Hotbar;         // Slot, Skill, Locked
        DataTable^ Equipment;      // item columns (see AddItemColumns)
        DataTable^ Bag;
        DataTable^ Storage;
        DataTable^ OtherItems;     // + a Container column
        DataTable^ AcceptedQuests; // Quest ID, Quest, Accepted, Progress
        DataTable^ CompletedQuests;// Quest ID, Quest

        // Throws (with a readable message) when the blob is not a version 3 role data block.
        // `roleData` = the raw role.RoleData column; the other values come from the role row.
        static CharacterDetail^ Parse(int roleId, String^ roleName, String^ account, String^ createTime,
                                      String^ loginTime, array<unsigned char>^ roleData);

        static String^ ClassNameOf(int classId);

    private:
        static void AddItemColumns(DataTable^ table, bool withContainer);
    };
}