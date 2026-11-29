#ifndef SERVER

// Client-only thermal paint for living entities while the helicopter FLIR is THERMAL.
// Intended hooks: LFHeliFLIRClientSession.ApplyVisionMode (on) and ClearVisionEffects (off / sight close).
// Public API: LFHeliFLIRThermalPaint.SetActive, .Tick, .ClearAll.
//
// Restoration invariant (a painted entity cannot remain glowing):
// Every SetObjectTexture / SetObjectMaterial performed by this module is paired with a
// record in s_Painted that holds the pre-paint GetObjectTexture / GetObjectMaterial values.
// A record stays painted only if the current scan reaffirms it (alive, inside the
// DYNAMIC query radius, in front of the camera, and LOS within the raycast budget).
// RestoreUnseen runs before Scan returns, so leaving radius, death, despawn, a dropped
// clothing item, a failed LOS, or a spent raycast budget is a restore. SetActive(false)
// and ClearAll restore the whole set. Tick while inactive drains leftovers if a caller
// stopped without ClearAll. A deleted entity leaves a null m_Entity; the record is
// dropped because the mesh is gone. There is no paint path that skips registration.

static const string LFHELI_FLIR_THERMAL_TEX_HOT = "LFHeliCore\\data\\thermal\\lfheli_thermal_hot.paa";
static const string LFHELI_FLIR_THERMAL_TEX_WARM = "LFHeliCore\\data\\thermal\\lfheli_thermal_warm.paa";
static const string LFHELI_FLIR_THERMAL_MAT_GLOW = "LFHeliCore\\data\\thermal\\lfheli_thermal_glow.rvmat";
// Clothing reads cooler than skin: cloth insulates, so a dressed torso should not burn as
// bright as a bare arm. Same hue as the hot tier, roughly 40% of its emissive.
static const string LFHELI_FLIR_THERMAL_MAT_CLOTH = "LFHeliCore\\data\\thermal\\lfheli_thermal_glowmid.rvmat";
static const string LFHELI_FLIR_THERMAL_MAT_DIM = "LFHeliCore\\data\\thermal\\lfheli_thermal_glowdim.rvmat";

static const float LFHELI_FLIR_THERMAL_SCAN_INTERVAL_S = 0.5;
// Product: leave at 1200 until a flight with men>=1 measures the player-replication
// ceiling. liveM==paintM==382 is the AI bubble, not a paint bug. The next build
// cuts this to 450 only if that flight's liveM stays <=420; cut to 600 if qms+lms
// exceeds 8 ms. Those cuts live in the lote measurement, not here.
static const float LFHELI_FLIR_THERMAL_SCAN_RADIUS_M = 1200.0;
static const float LFHELI_FLIR_THERMAL_FRUSTUM_DOT = -0.1;
static const float LFHELI_FLIR_THERMAL_RAY_PUSH_M = 4.0;
static const float LFHELI_FLIR_THERMAL_AIM_HEIGHT_M = 1.0;
static const int LFHELI_FLIR_THERMAL_MAX_SELECTIONS = 16;
static const int LFHELI_FLIR_THERMAL_FALLBACK_SELECTIONS = 12;
static const int LFHELI_FLIR_THERMAL_MAX_RAYCASTS = 192;
static const int LFHELI_FLIR_THERMAL_POOL_SIZE = 384;
static const int LFHELI_FLIR_THERMAL_KIND_NONE = 0;
static const int LFHELI_FLIR_THERMAL_KIND_PLAYER = 1;
static const int LFHELI_FLIR_THERMAL_KIND_ANIMAL = 2;
static const int LFHELI_FLIR_THERMAL_KIND_INFECTED = 3;

class LFHeliFLIRThermalPaintRecord
{
    EntityAI m_Entity;
    ref TStringArray m_OriginalTextures;
    ref TStringArray m_OriginalMaterials;
    int m_SelectionCount;
    bool m_SeenThisScan;
    bool m_FromHsd;

    void LFHeliFLIRThermalPaintRecord()
    {
        m_OriginalTextures = new TStringArray;
        m_OriginalMaterials = new TStringArray;
        m_SelectionCount = 0;
        m_SeenThisScan = false;
        m_FromHsd = false;
    }
};

class LFHeliFLIRThermalPaint
{
    protected static bool s_Inited;
    protected static bool s_Active;
    protected static float s_Accum;
    protected static int s_RaycastsThisScan;
    protected static ref array<ref LFHeliFLIRThermalPaintRecord> s_Painted;
    protected static ref array<ref LFHeliFLIRThermalPaintRecord> s_Pool;
    protected static ref array<EntityAI> s_ScanEntities;
    // Clothing slots that cover a character's silhouette, resolved to ids once.
    protected static ref array<int> s_CharacterSlotIds;
    // Characters whose face/hands channel this session overrode. Restore is
    // PluginLifespan.SynchBeardVisual using the remote's NetSynced lifespan state;
    // no orig tex/mat pair is stored.
    protected static ref array<Man> s_FacePainted;
    protected static int s_ScanCounter;
    protected static int s_LivingSeen;
    protected static int s_MenSeen;
    protected static int s_InfSeen;
    protected static int s_AnimSeen;
    protected static int s_AnimPainted;
    protected static int s_FrustumPass;
    protected static int s_RootsPainted;
    protected static int s_RejLos;
    protected static int s_RejBudget;
    protected static int s_RejFrust;
    protected static int s_PlWithCloth;
    protected static float s_MaxLiveDistSq;
    protected static float s_MaxPaintDistSq;

    static void SetActive(bool active)
    {
        string activeStr;

        EnsureInit();

        if (active)
        {
            s_Active = true;
            s_Accum = 0.0;
            Scan();
            activeStr = "1";
            Print("[LFHELI-FLIR-THERMAL] active=" + activeStr);
            return;
        }

        s_Active = false;
        s_Accum = 0.0;
        ClearAll();
        activeStr = "0";
        Print("[LFHELI-FLIR-THERMAL] active=" + activeStr);
    }

    static void Tick(float timeSlice)
    {
        int leftover;

        EnsureInit();

        if (!s_Active)
        {
            leftover = s_Painted.Count();
            if (leftover > 0)
                ClearAll();
            return;
        }

        s_Accum = s_Accum + timeSlice;
        if (s_Accum < LFHELI_FLIR_THERMAL_SCAN_INTERVAL_S)
            return;

        s_Accum = 0.0;
        Scan();
    }

    static void ClearAll()
    {
        int i;
        int count;
        LFHeliFLIRThermalPaintRecord rec;
        string countStr;

        EnsureInit();

        count = s_Painted.Count();
        countStr = count.ToString();
        for (i = count - 1; i >= 0; i = i - 1)
        {
            rec = s_Painted[i];
            RestoreRecord(rec);
            RecycleRecord(rec);
            s_Painted.Remove(i);
        }

        RestoreFaces();
        Print("[LFHELI-FLIR-THERMAL] clear count=" + countStr);
    }

    protected static void EnsureInit()
    {
        int i;
        LFHeliFLIRThermalPaintRecord rec;

        if (s_Inited)
            return;

        s_Painted = new array<ref LFHeliFLIRThermalPaintRecord>;
        s_Pool = new array<ref LFHeliFLIRThermalPaintRecord>;
        s_ScanEntities = new array<EntityAI>;

        for (i = 0; i < LFHELI_FLIR_THERMAL_POOL_SIZE; i = i + 1)
        {
            rec = new LFHeliFLIRThermalPaintRecord();
            s_Pool.Insert(rec);
        }

        s_Active = false;
        s_Accum = 0.0;
        s_RaycastsThisScan = 0;
        // InventorySlots.GetSlotIdFromString: used the same way by vanilla at
        // scripts\3_game\analytics\analyticsmanagerclient.c:101
        s_FacePainted = new array<Man>;
        s_CharacterSlotIds = new array<int>;
        // Names verified against vanilla usage, not copied from the reference mod: "Legs" is
        // used 9x in scripts/ and "legs" never. "Head" is the vanilla head slot
        // (playerbase.c:2431); "Headgear" is the helmet. GetSlotIdFromString returns
        // INVALID for an unknown name and the loop skips it in silence
        // (inventoryslots.c:27-38), so a wrong name costs a body part with no error.
        // Both casings are inserted where there is any doubt: an INVALID entry is free.
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Head"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Headgear"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Mask"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Eyewear"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Body"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Vest"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Back"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Hips"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Gloves"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Armband"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Shoulder"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Legs"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("legs"));
        s_CharacterSlotIds.Insert(InventorySlots.GetSlotIdFromString("Feet"));

        s_Inited = true;
    }

    // Per scan (0.5 s, not per frame): 1x SceneGetEntitiesInBox DYNAMIC from sea
    // to camera, living-entity filter, circular XZ clip, up to MAX_RAYCASTS
    // RayCastBullet tests and SetObjectTexture/Material on first paint. Engine-stomp
    // refresh applies only to HiddenSelectionsData records; fallback records paint once
    // and recover by falling through unseen. No new in this path; records come from
    // s_Pool. Faces restore only in ClearAll and for men not reaffirmed this scan.

    protected static void Scan()
    {
        DayZPlayer localPlayer;
        IEntity parentEnt;
        Object ignoreObj;
        EntityAI eai;
        vector camPos;
        vector camDir;
        vector fromPos;
        vector targetPos;
        vector toTarget;
        vector aimPos;
        vector min;
        vector max;
        float distSq;
        float dot;
        float radius;
        float radiusSq;
        float seaMin;
        float dx;
        float dz;
        int objectCount;
        int d;
        int kind;
        int scanStartMs;
        int scanCostMs;
        int queryStartMs;
        int queryCostMs;
        int liveM;
        int paintM;
        string costLine;
        bool isAlive;
        bool isMan;
        bool losOk;
        bool budgetHit;
        bool skipProbeEmitted;
        bool didRefresh;
        string tex;
        string mat;

        if (!g_Game)
            return;

        // IsDedicatedServer: scripts\3_game\global\game.c:1127
        if (g_Game.IsDedicatedServer())
            return;

        // GetPlayer: scripts\3_game\global\game.c:946
        // Native camera getters are unsafe before the local player exists.
        localPlayer = g_Game.GetPlayer();
        if (!localPlayer)
            return;

        // GetCurrentCameraPosition / GetCurrentCameraDirection: scripts\3_game\global\game.c:730-731
        camPos = g_Game.GetCurrentCameraPosition();
        camDir = g_Game.GetCurrentCameraDirection();
        fromPos = camPos + (camDir * LFHELI_FLIR_THERMAL_RAY_PUSH_M);

        // IEntity.GetParent: scripts\1_core\proto\enentity.c:571
        parentEnt = localPlayer.GetParent();
        ignoreObj = Object.Cast(parentEnt);
        if (!ignoreObj)
            ignoreObj = localPlayer;

        radius = LFHELI_FLIR_THERMAL_SCAN_RADIUS_M;
        radiusSq = radius * radius;
        // SurfaceGetSeaLevelMin: scripts\3_game\global\game.c:1174
        seaMin = g_Game.SurfaceGetSeaLevelMin();
        min[0] = camPos[0] - radius;
        min[1] = seaMin - 5.0;
        min[2] = camPos[2] - radius;
        max[0] = camPos[0] + radius;
        max[1] = camPos[1] + 100.0;
        max[2] = camPos[2] + radius;

        s_ScanEntities.Clear();
        // SceneGetEntitiesInBox: scripts\4_world\entities\dayzplayerutils.c:75
        // QueryFlags.DYNAMIC: dayzplayerutils.c:7. Box is sea-to-heli, not a cube centered on the camera.
        queryStartMs = g_Game.GetTime();
        DayZPlayerUtils.SceneGetEntitiesInBox(min, max, s_ScanEntities, QueryFlags.DYNAMIC);

        objectCount = s_ScanEntities.Count();
        s_RaycastsThisScan = 0;
        s_LivingSeen = 0;
        s_MenSeen = 0;
        s_InfSeen = 0;
        s_AnimSeen = 0;
        s_AnimPainted = 0;
        s_FrustumPass = 0;
        s_RootsPainted = 0;
        s_RejLos = 0;
        s_RejBudget = 0;
        s_RejFrust = 0;
        s_PlWithCloth = 0;
        s_MaxLiveDistSq = 0.0;
        s_MaxPaintDistSq = 0.0;
        skipProbeEmitted = false;
        scanStartMs = g_Game.GetTime();
        MarkAllUnseen();

        for (d = 0; d < objectCount; d = d + 1)
        {
            eai = s_ScanEntities[d];
            if (!eai)
                continue;

            if (eai == localPlayer)
                continue;

            // IsAlive: scripts\3_game\entities\object.c:523
            isAlive = eai.IsAlive();
            if (!isAlive)
                continue;

            kind = LFHELI_FLIR_THERMAL_KIND_NONE;
            // IsMan: scripts\3_game\entities\object.c:529
            isMan = eai.IsMan();
            if (isMan)
            {
                kind = LFHELI_FLIR_THERMAL_KIND_PLAYER;
            }
            else
            {
                // IsZombie: scripts\3_game\entities\entityai.c:734
                // IsAnimal: scripts\3_game\entities\entityai.c:729
                if (eai.IsZombie())
                    kind = LFHELI_FLIR_THERMAL_KIND_INFECTED;
                else if (eai.IsAnimal())
                    kind = LFHELI_FLIR_THERMAL_KIND_ANIMAL;
            }

            if (kind == LFHELI_FLIR_THERMAL_KIND_NONE)
                continue;

            // GetPosition: scripts\3_game\entities\object.c:293
            targetPos = eai.GetPosition();
            dx = targetPos[0] - camPos[0];
            dz = targetPos[2] - camPos[2];
            if ((dx * dx) + (dz * dz) > radiusSq)
                continue;

            // vector.DistanceSq: scripts\1_core\proto\enconvert.c:210
            distSq = vector.DistanceSq(camPos, targetPos);

            s_LivingSeen = s_LivingSeen + 1;
            if (kind == LFHELI_FLIR_THERMAL_KIND_PLAYER)
                s_MenSeen = s_MenSeen + 1;
            else if (kind == LFHELI_FLIR_THERMAL_KIND_INFECTED)
                s_InfSeen = s_InfSeen + 1;
            else if (kind == LFHELI_FLIR_THERMAL_KIND_ANIMAL)
                s_AnimSeen = s_AnimSeen + 1;
            if (distSq > s_MaxLiveDistSq)
                s_MaxLiveDistSq = distSq;

            toTarget = targetPos - camPos;
            // vector.Normalize: scripts\1_core\proto\enconvert.c:153
            toTarget.Normalize();
            // vector.Dot: scripts\1_core\proto\enconvert.c:284
            dot = vector.Dot(camDir, toTarget);
            if (dot < LFHELI_FLIR_THERMAL_FRUSTUM_DOT)
            {
                s_RejFrust = s_RejFrust + 1;
                continue;
            }

            s_FrustumPass = s_FrustumPass + 1;

            budgetHit = false;
            if (s_RaycastsThisScan >= LFHELI_FLIR_THERMAL_MAX_RAYCASTS)
                budgetHit = true;

            if (budgetHit)
            {
                s_RejBudget = s_RejBudget + 1;
                if (!skipProbeEmitted)
                {
                    skipProbeEmitted = true;
                    EmitReasonProbe("budget", distSq);
                }
                continue;
            }

            aimPos = targetPos;
            aimPos[1] = aimPos[1] + LFHELI_FLIR_THERMAL_AIM_HEIGHT_M;
            s_RaycastsThisScan = s_RaycastsThisScan + 1;
            losOk = HasLineOfSight(fromPos, aimPos, ignoreObj);

            if (!losOk)
            {
                s_RejLos = s_RejLos + 1;
                if (!skipProbeEmitted)
                {
                    skipProbeEmitted = true;
                    EmitReasonProbe("los", distSq);
                }
                continue;
            }

            ResolveAssets(kind, tex, mat);
            didRefresh = PaintOrRefresh(eai, tex, mat);
            if (didRefresh)
            {
                if (!skipProbeEmitted)
                {
                    skipProbeEmitted = true;
                    EmitReasonProbe("refresh", distSq);
                }
            }
            s_RootsPainted = s_RootsPainted + 1;
            if (distSq > s_MaxPaintDistSq)
                s_MaxPaintDistSq = distSq;
            if (kind == LFHELI_FLIR_THERMAL_KIND_ANIMAL)
                s_AnimPainted = s_AnimPainted + 1;
            if (kind == LFHELI_FLIR_THERMAL_KIND_PLAYER)
                PaintCharacterSurfaces(eai, tex, mat);
        }

        RestoreUnseen();

        // Cost probe, one line every 10 scans (~5 s). objects = DYNAMIC-box
        // count; living = organisms that passed species classification and the
        // circular XZ clip; frust = those that also passed the camera cone;
        // roots = organisms that reached the root PaintOrRefresh; recs = painted
        // records (clothing included); men/inf/anim = living by species; animP =
        // animals among roots; liveM / paintM = farthest living / farthest root
        // in whole metres (liveM is before cone and LOS); rays = raycasts this
        // scan; qms = SceneGetEntitiesInBox wall time; lms = loop wall time
        // after the query; rejLos/rejBudget/rejFrust = cone members dropped by
        // LOS / spent raycast budget / frustum; plWithCloth = painted players
        // that had at least one clothing attachment this scan.
        s_ScanCounter = s_ScanCounter + 1;
        if (s_ScanCounter >= 10)
        {
            s_ScanCounter = 0;
            queryCostMs = scanStartMs - queryStartMs;
            scanCostMs = g_Game.GetTime() - scanStartMs;
            liveM = 0;
            paintM = 0;
            if (s_MaxLiveDistSq > 0)
                liveM = Math.Sqrt(s_MaxLiveDistSq);
            if (s_MaxPaintDistSq > 0)
                paintM = Math.Sqrt(s_MaxPaintDistSq);
            costLine = "[LFHELI-FLIR-THERMAL] scan objects=" + objectCount.ToString();
            costLine = costLine + " living=" + s_LivingSeen.ToString();
            costLine = costLine + " frust=" + s_FrustumPass.ToString();
            costLine = costLine + " roots=" + s_RootsPainted.ToString();
            costLine = costLine + " recs=" + s_Painted.Count().ToString();
            costLine = costLine + " men=" + s_MenSeen.ToString();
            costLine = costLine + " inf=" + s_InfSeen.ToString();
            costLine = costLine + " anim=" + s_AnimSeen.ToString();
            costLine = costLine + " animP=" + s_AnimPainted.ToString();
            costLine = costLine + " liveM=" + liveM.ToString();
            costLine = costLine + " paintM=" + paintM.ToString();
            costLine = costLine + " rays=" + s_RaycastsThisScan.ToString();
            costLine = costLine + " qms=" + queryCostMs.ToString();
            costLine = costLine + " lms=" + scanCostMs.ToString();
            costLine = costLine + " rejLos=" + s_RejLos.ToString();
            costLine = costLine + " rejBudget=" + s_RejBudget.ToString();
            costLine = costLine + " rejFrust=" + s_RejFrust.ToString();
            costLine = costLine + " plWithCloth=" + s_PlWithCloth.ToString();
            Print(costLine);
        }
    }

    protected static void ResolveAssets(int kind, out string tex, out string mat)
    {
        tex = LFHELI_FLIR_THERMAL_TEX_HOT;
        mat = LFHELI_FLIR_THERMAL_MAT_GLOW;
        if (kind == LFHELI_FLIR_THERMAL_KIND_INFECTED)
        {
            tex = LFHELI_FLIR_THERMAL_TEX_WARM;
            mat = LFHELI_FLIR_THERMAL_MAT_DIM;
        }
    }

    protected static void EmitReasonProbe(string reason, float distSq)
    {
        int distM;
        string line;

        distM = 0;
        if (distSq > 0)
            distM = Math.Sqrt(distSq);
        line = "[LFHELI-FLIR-THERMAL] reason=" + reason;
        line = line + " dist=" + distM.ToString();
        Print(line);
    }

    protected static bool HasLineOfSight(vector fromPos, vector toPos, Object ignoreObj)
    {
        Object hitObject;
        vector hitPosition;
        vector hitNormal;
        float hitFraction;
        bool hit;
        PhxInteractionLayers mask;

        hitObject = null;
        hitPosition = vector.Zero;
        hitNormal = vector.Zero;
        hitFraction = 0.0;
        mask = PhxInteractionLayers.ITEM_LARGE | PhxInteractionLayers.BUILDING | PhxInteractionLayers.VEHICLE | PhxInteractionLayers.TERRAIN;
        // RayCastBullet: scripts\3_game\global\dayzphysics.c:211
        // true = blocker. TERRAIN is included because the scan origin is airborne.
        hit = DayZPhysics.RayCastBullet(fromPos, toPos, mask, ignoreObj, hitObject, hitPosition, hitNormal, hitFraction);
        if (hit)
            return false;
        return true;
    }

    // A character is painted SLOT BY SLOT, not by walking its attachments.
    //
    // What renders on a survivor is never the character entity: it is the clothing, each piece
    // its own entity, and - for every EMPTY slot - a per-slot PLACEHOLDER entity that draws the
    // bare body part. Walking only existing attachments therefore paints a dressed survivor and
    // leaves a naked one completely dark, which is exactly what the pilot measured on
    // 2026-08-19. FindAttachment / FindPlaceholderForSlot:
    // scripts\3_game\systems\inventory\inventory.c:224,257
    //
    // Face/hands use the dedicated Man channel (SetFaceTexture / SetFaceMaterial).
    // Restore does not capture a pair: PluginLifespan.SynchBeardVisual reapplies
    // the remote's NetSynced lifespan state. Call sits after the slot walk; order
    // vs placeholders no longer matters.
    protected static void PaintCharacterSurfaces(EntityAI character, string skinTex, string skinMat)
    {
        GameInventory inventory;
        EntityAI attachment;
        EntityAI placeholder;
        int slotCount;
        int i;
        int slotId;
        string clothMat;
        bool hadCloth;

        if (!character)
            return;

        clothMat = LFHELI_FLIR_THERMAL_MAT_CLOTH;
        hadCloth = false;

        inventory = character.GetInventory();
        if (!inventory)
            return;
        if (!s_CharacterSlotIds)
            return;

        slotCount = s_CharacterSlotIds.Count();
        for (i = 0; i < slotCount; i = i + 1)
        {
            slotId = s_CharacterSlotIds.Get(i);
            if (slotId < 0)
                continue;

            attachment = inventory.FindAttachment(slotId);
            if (attachment)
            {
                PaintOrRefresh(attachment, skinTex, clothMat);
                hadCloth = true;
                continue;
            }

            placeholder = inventory.FindPlaceholderForSlot(slotId);
            if (placeholder)
                PaintOrRefresh(placeholder, skinTex, skinMat);
        }

        if (hadCloth)
            s_PlWithCloth = s_PlWithCloth + 1;

        PaintFaceAndHands(character, skinTex, skinMat);
    }

    // Face and hands ride a dedicated engine channel (man.c:32-35). Fail-closed:
    // only PlayerBase is painted, and only if PluginLifespan.GetInstance() exists
    // so restore can call SynchBeardVisual (pluginlifespan.c:40-43, 365-406).
    // Head_Default hiddenSelections are beard/hair only (heads/config.cpp:940);
    // those are not a restore pair. A stuck glowing face outlives the sight; an
    // unpainted head does not.
    protected static void PaintFaceAndHands(EntityAI character, string tex, string mat)
    {
        Man man;
        PlayerBase pb;
        PluginLifespan lifespan;
        int idx;

        man = Man.Cast(character);
        if (!man)
            return;

        pb = PlayerBase.Cast(man);
        if (!pb)
            return;

        // PluginLifespan.GetInstance: scripts\4_world\plugins\pluginbase\pluginlifespan.c:40-43
        lifespan = PluginLifespan.GetInstance();
        if (!lifespan)
            return;

        idx = s_FacePainted.Find(man);
        if (idx != -1)
            return;

        s_FacePainted.Insert(man);
        man.SetFaceTexture(tex);
        man.SetFaceMaterial(mat);
    }

    // Called from ClearAll (full drain) and from the unseen sweep for men not
    // reaffirmed this scan. A man who stays painted is not touched every 0.5 s.
    // Restore is SynchBeardVisual(player, GetLifeSpanState()) — the same path
    // the client uses for remote beard (playerbase.c:5892-5896, 6846-6849).
    protected static void RestoreFaces()
    {
        int i;
        int count;
        Man man;
        PlayerBase pb;
        PluginLifespan lifespan;

        if (!s_FacePainted)
            return;

        count = s_FacePainted.Count();
        for (i = count - 1; i >= 0; i = i - 1)
        {
            man = s_FacePainted.Get(i);
            if (man)
            {
                pb = PlayerBase.Cast(man);
                if (pb)
                {
                    lifespan = PluginLifespan.GetInstance();
                    if (lifespan)
                        lifespan.SynchBeardVisual(pb, pb.GetLifeSpanState());
                }
            }
            s_FacePainted.Remove(i);
        }
    }

    protected static bool PaintOrRefresh(EntityAI target, string tex, string mat)
    {
        LFHeliFLIRThermalPaintRecord rec;
        HiddenSelectionsData hsd;
        int selCount;
        int i;
        string oldTex;
        string oldMat;
        bool refreshed;
        bool fromHsd;

        refreshed = false;
        fromHsd = false;
        if (!target)
            return false;

        rec = FindRecord(target);
        if (rec)
        {
            rec.m_SeenThisScan = true;
            if (!rec.m_FromHsd)
                return false;
            selCount = rec.m_SelectionCount;
            for (i = 0; i < selCount; i = i + 1)
            {
                oldTex = target.GetObjectTexture(i);
                oldMat = target.GetObjectMaterial(i);
                if (oldTex != tex)
                {
                    target.SetObjectTexture(i, tex);
                    refreshed = true;
                }
                if (oldMat != mat)
                {
                    target.SetObjectMaterial(i, mat);
                    refreshed = true;
                }
            }
            return refreshed;
        }

        rec = AcquireRecord();
        if (!rec)
            return false;

        rec.m_Entity = target;
        rec.m_SeenThisScan = true;
        rec.m_OriginalTextures.Clear();
        rec.m_OriginalMaterials.Clear();

        selCount = 0;
        // GetHiddenSelectionsData: scripts\3_game\entities\entityai.c:2786
        // Object.GetHiddenSelections at scripts\3_game\entities\object.c:126 allocates; the cached data path does not.
        hsd = target.GetHiddenSelectionsData();
        if (hsd)
        {
            if (hsd.m_HiddenSelections)
                selCount = hsd.m_HiddenSelections.Count();
        }
        if (selCount > 0)
            fromHsd = true;
        if (selCount <= 0)
            selCount = LFHELI_FLIR_THERMAL_FALLBACK_SELECTIONS;
        if (selCount > LFHELI_FLIR_THERMAL_MAX_SELECTIONS)
            selCount = LFHELI_FLIR_THERMAL_MAX_SELECTIONS;

        rec.m_SelectionCount = selCount;
        rec.m_FromHsd = fromHsd;

        for (i = 0; i < selCount; i = i + 1)
        {
            // GetObjectTexture / GetObjectMaterial: scripts\3_game\entities\entityai.c:2897,2900
            oldTex = target.GetObjectTexture(i);
            oldMat = target.GetObjectMaterial(i);
            rec.m_OriginalTextures.Insert(oldTex);
            rec.m_OriginalMaterials.Insert(oldMat);
            // SetObjectTexture / SetObjectMaterial: scripts\3_game\entities\entityai.c:2896,2899
            target.SetObjectTexture(i, tex);
            target.SetObjectMaterial(i, mat);
        }

        s_Painted.Insert(rec);
        return false;
    }

    protected static void MarkAllUnseen()
    {
        int i;
        int count;
        LFHeliFLIRThermalPaintRecord rec;

        count = s_Painted.Count();
        for (i = 0; i < count; i = i + 1)
        {
            rec = s_Painted[i];
            if (rec)
                rec.m_SeenThisScan = false;
        }
    }

    protected static void RestoreUnseen()
    {
        int i;
        int count;
        LFHeliFLIRThermalPaintRecord rec;
        bool keep;

        count = s_Painted.Count();
        for (i = count - 1; i >= 0; i = i - 1)
        {
            rec = s_Painted[i];
            keep = false;
            if (rec)
            {
                if (rec.m_Entity)
                {
                    if (rec.m_SeenThisScan)
                        keep = true;
                }
            }

            if (keep)
                continue;

            RestoreRecord(rec);
            RecycleRecord(rec);
            s_Painted.Remove(i);
        }

        RestoreUnseenFaces();
    }

    // After the record sweep: restore face/hands only for men whose root was
    // not reaffirmed this scan. FindRecord is null for those because RestoreUnseen
    // already dropped the unseen records. Restore is SynchBeardVisual, same as
    // RestoreFaces.
    protected static void RestoreUnseenFaces()
    {
        int i;
        int count;
        Man man;
        PlayerBase pb;
        PluginLifespan lifespan;
        LFHeliFLIRThermalPaintRecord rec;
        bool keep;

        if (!s_FacePainted)
            return;

        count = s_FacePainted.Count();
        for (i = count - 1; i >= 0; i = i - 1)
        {
            man = s_FacePainted.Get(i);
            keep = false;
            if (man)
            {
                rec = FindRecord(man);
                if (rec)
                {
                    if (rec.m_SeenThisScan)
                        keep = true;
                }
            }

            if (keep)
                continue;

            if (man)
            {
                pb = PlayerBase.Cast(man);
                if (pb)
                {
                    lifespan = PluginLifespan.GetInstance();
                    if (lifespan)
                        lifespan.SynchBeardVisual(pb, pb.GetLifeSpanState());
                }
            }
            s_FacePainted.Remove(i);
        }
    }

    protected static void RestoreRecord(LFHeliFLIRThermalPaintRecord rec)
    {
        EntityAI target;
        int i;
        int selCount;
        int texCount;
        int matCount;
        string oldTex;
        string oldMat;

        if (!rec)
            return;

        target = rec.m_Entity;
        if (!target)
            return;

        selCount = rec.m_SelectionCount;
        texCount = 0;
        matCount = 0;
        if (rec.m_OriginalTextures)
            texCount = rec.m_OriginalTextures.Count();
        if (rec.m_OriginalMaterials)
            matCount = rec.m_OriginalMaterials.Count();

        for (i = 0; i < selCount; i = i + 1)
        {
            oldTex = "";
            oldMat = "";
            if (i < texCount)
                oldTex = rec.m_OriginalTextures.Get(i);
            if (i < matCount)
                oldMat = rec.m_OriginalMaterials.Get(i);
            target.SetObjectTexture(i, oldTex);
            target.SetObjectMaterial(i, oldMat);
        }
    }

    protected static LFHeliFLIRThermalPaintRecord FindRecord(EntityAI target)
    {
        int i;
        int count;
        LFHeliFLIRThermalPaintRecord rec;

        if (!target)
            return null;

        count = s_Painted.Count();
        for (i = 0; i < count; i = i + 1)
        {
            rec = s_Painted[i];
            if (!rec)
                continue;
            if (rec.m_Entity == target)
                return rec;
        }

        return null;
    }

    protected static LFHeliFLIRThermalPaintRecord AcquireRecord()
    {
        int last;
        LFHeliFLIRThermalPaintRecord rec;

        last = s_Pool.Count() - 1;
        if (last < 0)
            return null;

        rec = s_Pool.Get(last);
        s_Pool.Remove(last);
        return rec;
    }

    protected static void RecycleRecord(LFHeliFLIRThermalPaintRecord rec)
    {
        if (!rec)
            return;

        rec.m_Entity = null;
        rec.m_SelectionCount = 0;
        rec.m_SeenThisScan = false;
        rec.m_FromHsd = false;
        if (rec.m_OriginalTextures)
            rec.m_OriginalTextures.Clear();
        if (rec.m_OriginalMaterials)
            rec.m_OriginalMaterials.Clear();
        s_Pool.Insert(rec);
    }
};

#endif
