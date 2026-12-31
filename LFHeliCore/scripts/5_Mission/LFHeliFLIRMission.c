// ============================================================================
// OH-1 FLIR F0 mission bridge.
// ============================================================================

#ifdef SERVER

modded class MissionServer
{
#ifdef DIAG
    protected bool m_LFHeliCellSpawnArmed;
    protected bool m_LFHeliCellSpawned;
    protected LFHeli_Base m_LFHeliCellHeli;
    protected int m_LFHeliCellEngineChecks;
    // FLIR F0 autotest closure: the autotest only ENTERS (LFHeliFLIRSpike.c:1924-1926), so the exit
    // path needed a keyboard. Counting watcher ticks with a live session lets the cell force the
    // cancel and exercise force-exit -> SelectPlayer -> confirm -> repossession unattended.
    protected int m_LFHeliCellFlirTicks;
    protected bool m_LFHeliCellFlirCancelled;
    // K-candidate batches (-lfheliCellClasses=A,B,...): each new connection
    // retires the previous cell heli and spawns the next classname, so one
    // server boot serves K paired cells. The generation stamp keeps a stale
    // engine watcher from a retired heli out of the fresh one.
    protected ref TStringArray m_LFHeliCellClasses;
    protected int m_LFHeliCellClassIndex;
    protected int m_LFHeliCellSpawnGen;
#endif

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
#ifdef DIAG
        LFHeliFLIRAutotestServer.OnMissionUpdate();
#endif
    }

#ifdef DIAG
    override void InvokeOnConnect(PlayerBase player, PlayerIdentity identity)
    {
        string value;
        string line;
        vector pos;
        vector playerPos;
        Object obj;
        LFHeli_Base heli;
        float dist;
        TStringArray siteParts;
        float siteX;
        float siteZ;
        float siteY;

        string classesValue;
        string spawnClass;

        super.InvokeOnConnect(player, identity);

        if (!GetGame().CommandlineGetParam("lfheliCellSpawn", value))
            return;
        if (!player)
            return;

        spawnClass = "LFHeli_OH1";
        if (!m_LFHeliCellClasses && GetGame().CommandlineGetParam("lfheliCellClasses", classesValue))
        {
            m_LFHeliCellClasses = new TStringArray;
            classesValue.Split(",", m_LFHeliCellClasses);
        }
        if (m_LFHeliCellClasses)
        {
            if (m_LFHeliCellClassIndex >= m_LFHeliCellClasses.Count())
                return;
            spawnClass = m_LFHeliCellClasses.Get(m_LFHeliCellClassIndex);
            if (m_LFHeliCellHeli)
            {
                Print("[LFHELI-CELL] v=1 side=A ev=despawn class=" + m_LFHeliCellHeli.GetType());
                GetGame().ObjectDelete(m_LFHeliCellHeli);
                m_LFHeliCellHeli = null;
            }
        }
        else if (m_LFHeliCellSpawned)
            return;

        playerPos = player.GetPosition();
        pos = playerPos + player.GetDirection() * 12;
        // Fixed cell site "<x>,<z>": spawn there and bring the player 12 m south of it,
        // so the random player spawn (slopes, trees, roofs) cannot decide the cell.
        if (value.Contains(","))
        {
            siteParts = new TStringArray;
            value.Split(",", siteParts);
            if (siteParts.Count() >= 2)
            {
                siteX = siteParts.Get(0).ToFloat();
                siteZ = siteParts.Get(1).ToFloat();
                siteY = GetGame().SurfaceY(siteX, siteZ);
                pos = Vector(siteX, siteY, siteZ);
                playerPos = Vector(siteX, GetGame().SurfaceY(siteX, siteZ - 12.0), siteZ - 12.0);
                player.SetPosition(playerPos);
                line = "[LFHELI-CELL] v=1 side=A ev=site pos=" + pos.ToString() + " player=" + playerPos.ToString();
                Print(line);
            }
        }
        obj = GetGame().CreateObjectEx(spawnClass, pos, ECE_PLACE_ON_SURFACE);
        m_LFHeliCellSpawned = true;
        if (m_LFHeliCellClasses)
            m_LFHeliCellClassIndex = m_LFHeliCellClassIndex + 1;
        if (!obj)
        {
            Print("[LFHELI-CELL] v=1 side=A ev=spawn err reason=null");
            return;
        }

        heli = LFHeli_Base.Cast(obj);
        if (!heli)
        {
            Print("[LFHELI-CELL] v=1 side=A ev=spawn err reason=cast");
            return;
        }

        m_LFHeliCellHeli = heli;
        m_LFHeliCellSpawnArmed = true;
        m_LFHeliCellSpawnGen = m_LFHeliCellSpawnGen + 1;
        m_LFHeliCellEngineChecks = 0;
        m_LFHeliCellFlirTicks = 0;
        m_LFHeliCellFlirCancelled = false;
        dist = vector.Distance(playerPos, heli.GetPosition());
        line = "[LFHELI-CELL] v=1 side=A ev=spawn ok class=" + spawnClass;
        line = line + " idx=" + (m_LFHeliCellClassIndex - 1).ToString();
        line = line + " pos=" + heli.GetPosition().ToString();
        line = line + " dist=" + dist.ToString();
        Print(line);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHeliCellEngineWatch, 3000, false, m_LFHeliCellSpawnGen);
    }

    void LFHeliCellEngineWatch(int gen)
    {
        string line;
        bool crew0;
        bool engineOn;

        if (gen != m_LFHeliCellSpawnGen)
            return;

        m_LFHeliCellEngineChecks = m_LFHeliCellEngineChecks + 1;
        if (!m_LFHeliCellHeli)
        {
            Print("[LFHELI-CELL] v=1 side=A ev=watcher exhausted");
            return;
        }

        engineOn = m_LFHeliCellHeli.EngineIsOn();
        crew0 = m_LFHeliCellHeli.CrewMember(0) != null;
        if (!engineOn)
        {
            m_LFHeliCellHeli.EngineStart();
            line = "[LFHELI-CELL] v=1 side=A ev=engine reason=pre-crew check=" + m_LFHeliCellEngineChecks.ToString();
            Print(line);
        }
        else if (m_LFHeliCellSpawnArmed)
        {
            m_LFHeliCellSpawnArmed = false;
            line = "[LFHELI-CELL] v=1 side=A ev=engine on check=" + m_LFHeliCellEngineChecks.ToString();
            Print(line);
        }

        if (engineOn && LFHeliFLIRServerSession.HasSessionForHeli(m_LFHeliCellHeli))
        {
            m_LFHeliCellFlirTicks = m_LFHeliCellFlirTicks + 1;
            if (m_LFHeliCellFlirTicks >= 2 && !m_LFHeliCellFlirCancelled)
            {
                m_LFHeliCellFlirCancelled = true;
                line = "[LFHELI-CELL] v=1 side=A ev=flir-cancel reason=autotest_timed ticks=" + m_LFHeliCellFlirTicks.ToString();
                Print(line);
                LFHeliFLIRServerSession.CancelForHeli(m_LFHeliCellHeli, "autotest_timed");
            }
        }

        if (engineOn && crew0)
            return;

        if (m_LFHeliCellEngineChecks < 100)
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHeliCellEngineWatch, 3000, false, gen);
        else
            Print("[LFHELI-CELL] v=1 side=A ev=watcher exhausted");
    }
#endif
};

#endif

#ifndef SERVER

modded class MissionGameplay
{
    override void OnInit()
    {
        super.OnInit();

        IngameHud ingameHud = IngameHud.Cast(GetHud());
        if (ingameHud)
        {
            // GetHudPanelWidget() is the vanilla 90%-centered panel and clips its
            // children: the SafeCanvas is placed full-screen in screen space, so
            // anything left of the panel edge is cut (SF-5, HUDCANVAS probe:
            // parent r=96,54,1728,972 vs calc 0,0,1920,1080). HUD visibility is
            // decided in OnUpdate via LHUD_VEHICLE, not inherited from the panel,
            // so parent one level up; fall back to the panel when no parent exists.
            Widget hudParent = ingameHud.GetHudPanelWidget();
            if (hudParent && hudParent.GetParent())
                hudParent = hudParent.GetParent();
            LFHeliHUD.Init(hudParent);
            LFHeliFLIROverlay.Init(hudParent);
            LFHeliControls.Init(hudParent);
            GetGame().GetPostUpdateQueue(CALL_CATEGORY_GUI).Remove(LFHeliHudPostUpdate);
            GetGame().GetPostUpdateQueue(CALL_CATEGORY_GUI).Insert(LFHeliHudPostUpdate);
        }
    }

    override void ResetGUI()
    {
        if (m_LFHeliFLIRSkipResetGUI)
        {
            m_LFHeliFLIRSkipResetGUI = false;
            Print("[LFHELI-FLIR-F0] ResetGUI skipped for spectator entry");
            return;
        }

        super.ResetGUI();
    }

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        LFHeliFLIRClientSession.TickClient(timeslice);
        LFHeliFLIRThermalPaint.Tick(timeslice);
        LFHeli_Base.TickSeatedOthers();
#ifdef DIAG
        LFHeliFLIRAutotestClient.OnMissionUpdate(timeslice);
        LFHeliScriptedPilot.OnMissionUpdate(timeslice);
#endif

        LFHeliFLIROverlay flirOverlay = LFHeliFLIROverlay.Get();
        if (flirOverlay && flirOverlay.IsBuilt())
        {
            int flirMode;
            int flirZoom;
            float flirYaw;
            float flirPitch;
            bool flirUp = LFHeliFLIRClientSession.LFHeliFLIRViewHud(flirMode, flirZoom, flirYaw, flirPitch);
            flirOverlay.Show(flirUp);
            if (flirUp)
                flirOverlay.Tick(flirMode, flirZoom, flirYaw, flirPitch);
        }

        PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
        LFHeli_Base heli = null;
        bool showHud = false;
        bool atControls = false;
        // AC-B22: an unconscious pilot must not keep the HUD over the darkened screen.
        if (player && player.IsAlive() && !player.IsUnconscious())
        {
            HumanCommandVehicle vehicleCommand = player.GetCommand_Vehicle();
            if (vehicleCommand)
            {
                heli = LFHeli_Base.Cast(vehicleCommand.GetTransport());
                if (heli && vehicleCommand.GetVehicleSeat() == DayZPlayerConstants.VEHICLESEAT_DRIVER)
                {
                    atControls = true;
                    IngameHud ingameHud = IngameHud.Cast(GetHud());
                    if (ingameHud && ingameHud.GetHudVisibility().IsElementVisible(EHudElement.LHUD_VEHICLE))
                        showHud = true;
                }
            }
        }

        if (atControls && LFHeliTriggerFree())
            LFHeliTrigger.Tick(player, heli, timeslice);
        else
            LFHeliTrigger.Rest(timeslice);

        LFHeliControls controls = LFHeliControls.Get();
        if (controls)
        {
            if (atControls && LFHeliControlsFree())
                controls.Tick(heli, timeslice);
            else
                controls.Tick(null, timeslice);
        }

        LFHeliHUD heliHud = LFHeliHUD.Get();
        if (!heliHud || !heliHud.IsBuilt())
            return;
        heliHud.Show(showHud);
        if (showHud)
            heliHud.Tick(heli, timeslice);
    }

    // The fire button also belongs to every menu, the inventory, the chat and the FLIR.
    protected bool LFHeliTriggerFree()
    {
        int mode;
        int zoom;
        float yaw;
        float pitch;

        if (IsPaused() || !GetGame().GetInput().HasGameFocus())
            return false;
        if (GetGame().GetUIManager().GetMenu() || GetGame().GetUIManager().IsDialogVisible())
            return false;
        return !LFHeliFLIRClientSession.LFHeliFLIRViewHud(mode, zoom, yaw, pitch);
    }

    // The list of controls comes and goes with the action prompts of the game, and with the
    // view from the seat.
    protected bool LFHeliControlsFree()
    {
        int mode;
        int zoom;
        float yaw;
        float pitch;
        IngameHud hud = IngameHud.Cast(GetHud());

        if (!hud || hud.GetHudVisibility().IsContextFlagActive(IngameHudVisibility.HUD_HIDE_FLAGS))
            return false;
        if (GetGame().GetUIManager().GetMenu())
            return false;
        return !LFHeliFLIRClientSession.LFHeliFLIRViewHud(mode, zoom, yaw, pitch);
    }

    protected void LFHeliHudPostUpdate(float timeslice)
    {
        LFHeliHUD heliHud = LFHeliHUD.Get();
        if (heliHud)
            heliHud.PostTick();
    }

    // ESC closes the sight, and nothing else. Vanilla opens the in-game menu from Pause()
    // (missiongameplay.c:1262-1285), which the sight's own ESC edge would trigger in the same
    // frame - the operator left the FLIR straight into the pause screen. Suppressing Pause
    // while the view is held is narrower than swallowing the key: every other pause trigger
    // still works the moment the sight is down.
    override void Pause()
    {
        vector eyeWS;
        vector aimWS;

        if (LFHeliFLIRClientSession.LFHeliFLIRViewPose(eyeWS, aimWS))
            return;
        super.Pause();
    }

    override void OnMissionFinish()
    {
        GetGame().GetPostUpdateQueue(CALL_CATEGORY_GUI).Remove(LFHeliHudPostUpdate);
        LFHeliHUD.Shutdown();
        LFHeliFLIROverlay.Shutdown();
        LFHeliControls.Shutdown();
        LFHeliFLIRThermalPaint.ClearAll();
        LFHeliFLIRClientSession.ResetClient();
        super.OnMissionFinish();
    }
};

#endif

