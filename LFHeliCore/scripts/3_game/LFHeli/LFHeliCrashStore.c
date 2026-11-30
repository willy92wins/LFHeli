// ============================================================================
// LFHeliCrashStore - sidecar for permanent CRASHED state.
//
// The trailing LFHELI-STORE block on the entity OnStore stream is retired.
// J (2026-11-30) showed that reading an optional block after super.OnStoreLoad
// corrupts EntityAI scripted variables: CanRead() is true after a t3 save
// (no block of ours), Read(magic) succeeds with a non-LFH1 value, and the
// engine reports "Scripted variables corrupted upon LFHeli_OH1".
// Persistence lives at $profile:LFHeli\crash\<persistent-id>.json instead,
// keyed by EntityAI.GetPersistentID (entityai.c:3374).
//
// Vanilla (entityai.c:2934-2947) uses persistent id 0,0,0,0 as the sentinel
// for "no entity". That id must never form a sidecar path: two hulls could
// share 0_0_0_0.json. PathFor/WriteFor/ReadCrashed reject it (log, no write,
// no restore). Callers that need the write retry until the id is non-zero.
//
// DIAG: creating $profile:LFHeli\force_crash asks the next server-side
// LFHeli_Base to call CrashTransition() once and consume the file. A 100 m
// drop and SetHealth01(0) on the ground do not emit [LFHELI-CRASH].
// ============================================================================

class LFHeliCrashStoreData
{
    int StoreVersion;
    bool Crashed;

    void LFHeliCrashStoreData()
    {
        StoreVersion = LFHeliCrashStore.STORE_VERSION;
        Crashed = false;
    }
}

class LFHeliCrashStore
{
    static const int STORE_VERSION = 1;
    static const string PROFILE_DIR = "$profile:LFHeli";
    static const string STORE_DIR = "$profile:LFHeli\\crash";
    static const string FORCE_CRASH_PATH = "$profile:LFHeli\\force_crash";

    static bool IsZeroId(int b1, int b2, int b3, int b4)
    {
        return b1 == 0 && b2 == 0 && b3 == 0 && b4 == 0;
    }

    static bool HasPersistentId(EntityAI heli)
    {
        int b1;
        int b2;
        int b3;
        int b4;

        if (!heli)
            return false;
        heli.GetPersistentID(b1, b2, b3, b4);
        return !IsZeroId(b1, b2, b3, b4);
    }

    static string PathFor(EntityAI heli)
    {
        int b1;
        int b2;
        int b3;
        int b4;
        string key;

        if (!heli)
        {
            Print("[LFHELI-STORE] sidecar path rejected: no entity");
            return "";
        }
        heli.GetPersistentID(b1, b2, b3, b4);
        if (IsZeroId(b1, b2, b3, b4))
        {
            Print("[LFHELI-STORE] sidecar path rejected: zero persistent id 0,0,0,0");
            return "";
        }
        key = b1.ToString() + "_" + b2.ToString() + "_" + b3.ToString() + "_" + b4.ToString();
        return STORE_DIR + "\\" + key + ".json";
    }

    static void EnsureDir()
    {
        if (!FileExist(PROFILE_DIR))
            MakeDirectory(PROFILE_DIR);
        if (!FileExist(STORE_DIR))
            MakeDirectory(STORE_DIR);
    }

    static bool WriteFor(EntityAI heli, bool isCrashed)
    {
        LFHeliCrashStoreData data;
        string path;
        string err;

        if (!heli)
            return false;
        if (!HasPersistentId(heli))
        {
            Print("[LFHELI-STORE] sidecar write rejected: zero persistent id 0,0,0,0 (no 0_0_0_0.json)");
            return false;
        }
        EnsureDir();
        path = PathFor(heli);
        if (path == "")
            return false;
        data = new LFHeliCrashStoreData();
        data.StoreVersion = STORE_VERSION;
        data.Crashed = isCrashed;
        JsonFileLoader<LFHeliCrashStoreData>.SaveFile(path, data, err);
        if (err && err.Length() > 0)
        {
            Print("[LFHELI-STORE] sidecar write failed path=" + path + " err=" + err);
            return false;
        }
        return true;
    }

    static bool ReadCrashed(EntityAI heli)
    {
        LFHeliCrashStoreData data;
        string path;
        string err;

        if (!heli)
            return false;
        if (!HasPersistentId(heli))
        {
            Print("[LFHELI-STORE] sidecar read rejected: zero persistent id 0,0,0,0 (state not restored)");
            return false;
        }
        path = PathFor(heli);
        if (path == "")
            return false;
        if (!FileExist(path))
            return false;
        data = new LFHeliCrashStoreData();
        if (!JsonFileLoader<LFHeliCrashStoreData>.LoadFile(path, data, err))
        {
            Print("[LFHELI-STORE] sidecar unreadable, state not restored path=" + path);
            return false;
        }
        if (data.StoreVersion != STORE_VERSION)
        {
            Print("[LFHELI-STORE] sidecar unsupported version, state not restored");
            return false;
        }
        return data.Crashed;
    }

    // DIAG J hook: one-shot. The first server-side LFHeli_Base that sees the
    // file consumes it and must call CrashTransition() (emits [LFHELI-CRASH]).
    static bool ConsumeForceCrashMarker()
    {
        if (!FileExist(FORCE_CRASH_PATH))
            return false;
        DeleteFile(FORCE_CRASH_PATH);
        return true;
    }
}
