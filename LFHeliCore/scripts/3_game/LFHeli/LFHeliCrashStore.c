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
// Version rule: the data class starts at StoreVersion 0, so a file that does
// not name the member cannot inherit the supported version from a default. A
// sidecar counts only when LoadFile succeeds and StoreVersion is current;
// anything else restores nothing.
//
// Write rule: the file is rewritten in place and read back, because SaveFile
// returns true even for a short write. A valid sidecar that already holds the
// requested state is not rewritten: OnStoreSave asks for it on every save,
// and each needless rewrite is a window in which a cut loses the crash, while
// a file that is not valid already reads as "not crashed".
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
        // 0 is no version: a file that omits the member must not look current
        StoreVersion = 0;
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

    // Valid means the file loads and carries the current version. A missing
    // file is not valid and is not a failure, so nothing is printed here.
    // A failed load is retried once, on a fresh object: one failed read does
    // not show that the file is invalid, and calling an intact file invalid
    // lets WriteFor rewrite it, which is how a cut loses a recorded crash.
    static bool TryReadSidecar(string path, out bool crashed)
    {
        LFHeliCrashStoreData data;
        string err;
        bool loaded;

        crashed = false;
        if (path == "")
            return false;
        if (!FileExist(path))
            return false;
        data = new LFHeliCrashStoreData();
        loaded = JsonFileLoader<LFHeliCrashStoreData>.LoadFile(path, data, err);
        if (!loaded)
        {
            // a failed load may have filled part of the first object
            data = new LFHeliCrashStoreData();
            loaded = JsonFileLoader<LFHeliCrashStoreData>.LoadFile(path, data, err);
        }
        if (!loaded)
            return false;
        if (!data)
            return false;
        if (data.StoreVersion != STORE_VERSION)
            return false;
        crashed = data.Crashed;
        return true;
    }

    static bool WriteFor(EntityAI heli, bool isCrashed)
    {
        LFHeliCrashStoreData data;
        string path;
        string err;
        bool stored;
        bool saved;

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
        // a sidecar that reads as valid and already holds the state is left
        // alone: rewriting it is the write that could lose a recorded crash.
        // one that cannot be read, even at the second attempt, is rewritten,
        // because that is the only way a damaged file is repaired
        if (TryReadSidecar(path, stored))
        {
            if (stored == isCrashed)
                return true;
        }
        data = new LFHeliCrashStoreData();
        data.StoreVersion = STORE_VERSION;
        data.Crashed = isCrashed;
        saved = JsonFileLoader<LFHeliCrashStoreData>.SaveFile(path, data, err);
        if (!saved)
        {
            Print("[LFHELI-STORE] sidecar write failed path=" + path + " err=" + err);
            return false;
        }
        // SaveFile cannot report a short write, so the file is read back
        if (!TryReadSidecar(path, stored))
        {
            Print("[LFHELI-STORE] sidecar write not confirmed path=" + path);
            return false;
        }
        if (stored != isCrashed)
        {
            Print("[LFHELI-STORE] sidecar write not confirmed path=" + path);
            return false;
        }
        return true;
    }

    static bool ReadCrashed(EntityAI heli)
    {
        string path;
        bool crashed;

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
        if (!TryReadSidecar(path, crashed))
        {
            // a sidecar that is present but unusable is worth a line
            if (FileExist(path))
                Print("[LFHELI-STORE] sidecar invalid, state not restored path=" + path);
            return false;
        }
        return crashed;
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
