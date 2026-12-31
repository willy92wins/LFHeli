// ============================================================================
// LFHeliPlayerBase - client lifecycle for LFHeli pilot input exclusions.
// ============================================================================

modded class PlayerBase
{
    // Exclude activation disabled pending the group-registration A/B diagnosis
    // (W4F): activating "lfhelicopter" kills the whole input context. The car
    // action overlap while grounded is accepted until that is isolated.
    static const bool LFHELI_INPUT_EXCLUDE_ENABLED = false;

    // World-interact actions are evaluated from the PLAYER action map, not from
    // the global constructor pool alone (vanilla ActionOpenDoors pattern,
    // PlayerBase.c:1655-1657). Without this the toggle is constructed but its
    // ActionCondition is never evaluated against a cursor target.
    override void SetActions(out TInputActionMap InputActionMap)
    {
        // R22C-001: FLIR precedes vanilla ActionGetOutTransport for the shared F input.
        AddAction(ActionLFHeliEnterFLIR, InputActionMap);
        super.SetActions(InputActionMap);
        AddAction(ActionLFHeliOpenDoor, InputActionMap);
        AddAction(ActionLFHeliCloseDoor, InputActionMap);
        // Seated variants belong in the same map: vanilla puts its in-vehicle door
        // actions right here too (playerbase.c:1669-1670). Registering them only in
        // the global ActionConstructor builds the instance but never offers it,
        // because the manager walks the player's InputActionMap per input.
        AddAction(ActionLFHeliOpenDoorFromSeat, InputActionMap);
        AddAction(ActionLFHeliCloseDoorFromSeat, InputActionMap);
    }

    protected bool m_LFHeliInputExcludeActive;
    protected bool m_LFHeliFLIRSkipOnSelectPlayer;

#ifdef DIAG
    // Test-only auto-get-in (celda COM/pivot 2026-08-12). Runtime-gated by the
    // -lfheliAutoGetIn CLI param: retail clients never pass it. Placement is
    // server-authoritative and its receiver is additionally compiled only for
    // SERVER+DIAG, so retail servers reject the diagnostic RPC by absence.
    static const int LFHELI_RPC_AUTOGETIN_PLACE_REQUEST = 0x4C48A1F0;
    static const int LFHELI_AUTOGETIN_MAX_TICKS = 30;
    static const int LFHELI_AUTOGETIN_PLACE_WAIT_TICKS = 5;
    static const float LFHELI_AUTOGETIN_REACH_DISTANCE = 1.0;
    static const float LFHELI_AUTOGETIN_SEARCH_RADIUS = 200.0;
    static const float LFHELI_AUTOGETIN_SERVER_MAX_DISTANCE = 25.0;

    protected bool m_LFHeliAutoGetInStarted;
    protected bool m_LFHeliAutoGetInDone;
    protected bool m_LFHeliAutoGetInPlaceRequested;
    protected bool m_LFHeliAutoGetInServerPlaced;
    protected float m_LFHeliAutoGetInServerPlacedAt;
    // Server placement is re-armed after this cooldown when the player is out of any
    // vehicle (scripted exit3 re-entry); the guard still stops repeated teleports within
    // one get-in attempt sequence.
    static const float LFHELI_AUTOGETIN_PLACE_COOLDOWN_S = 15.0;
    protected int m_LFHeliAutoGetInTicks;
    protected int m_LFHeliAutoGetInWaitTicks;
    protected int m_LFHeliAutoGetInAttempts;
    protected ref array<Object> m_LFHeliAutoGetInObjects;
    protected ref array<CargoBase> m_LFHeliAutoGetInProxyCargos;
    protected ref TStringArray m_LFHeliAutoGetInSelections;

    protected string LFHeliAutoGetInClip(string value, int maxLength)
    {
        if (value.Length() <= maxLength)
            return value;
        return value.Substring(0, maxLength - 1) + "~";
    }

    protected string LFHeliAutoGetInVectorText(vector value)
    {
        return LFHeliAutoGetInClip(value.ToString(), 52);
    }

    protected string LFHeliAutoGetInFloatText(float value)
    {
        return LFHeliAutoGetInClip(value.ToString(), 16);
    }

    protected void LFHeliAutoGetInEnsureBuffers()
    {
        if (!m_LFHeliAutoGetInObjects)
            m_LFHeliAutoGetInObjects = new array<Object>;
        if (!m_LFHeliAutoGetInProxyCargos)
            m_LFHeliAutoGetInProxyCargos = new array<CargoBase>;
        if (!m_LFHeliAutoGetInSelections)
            m_LFHeliAutoGetInSelections = new TStringArray;
    }

    protected bool LFHeliAutoGetInResolveDoorPoint(LFHeli_Base heli, string selection, out string doorPoint, out vector doorPos)
    {
        doorPoint = "";
        doorPos = vector.Zero;
        if (!heli)
            return false;

        doorPoint = heli.GetDoorConditionPointFromSelection(selection);
        if (doorPoint.Length() == 0 || !heli.MemoryPointExists(doorPoint))
            return false;

        doorPos = heli.ModelToWorld(heli.GetMemoryPointPos(doorPoint));
        return true;
    }

    protected void LFHeliAutoGetInStart()
    {
        string value;

        if (m_LFHeliAutoGetInDone || m_LFHeliAutoGetInStarted)
            return;
        bool armed = GetGame().CommandlineGetParam("lfheliAutoGetIn", value);
        bool defDiag = false;
        bool defDev = false;
#ifdef DIAG
        defDiag = true;
#endif
#ifdef DEVELOPER
        defDev = true;
#endif
        Print("[LFHELI-AUTOGETIN] start armed=" + armed.ToString() + " dedicated=" + GetGame().IsDedicatedServer().ToString() + " isLocal=" + (GetGame().GetPlayer() == this).ToString() + " defines diag=" + defDiag.ToString() + " dev=" + defDev.ToString());
        if (GetGame().IsDedicatedServer() || GetGame().GetPlayer() != this)
            return;
        if (!armed)
            return;

        LFHeliAutoGetInEnsureBuffers();
        m_LFHeliAutoGetInStarted = true;
        m_LFHeliAutoGetInTicks = 0;
        m_LFHeliAutoGetInWaitTicks = 0;
        m_LFHeliAutoGetInAttempts = 0;
        m_LFHeliAutoGetInPlaceRequested = false;
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHeliAutoGetInTick, 2000, false);
    }

    // The decision fields are deliberately first. Every emitted payload is capped
    // so the complete client script-log line remains below 240 characters.
    protected void LFHeliAutoGetInProbe(LFHeli_Base heli, ActionBase getInAction, ActionTarget getInTarget, int componentIndex, float doorDistXZ)
    {
        vector playerPos = GetPosition();
        vector heliPos = heli.GetPosition();
        vector heliOri = heli.GetOrientation();
        vector planarDelta = playerPos - heliPos;
        planarDelta[1] = 0;

        bool reachAny = false;
        int selectionIndex;
        for (selectionIndex = 0; selectionIndex < m_LFHeliAutoGetInSelections.Count(); selectionIndex++)
        {
            if (heli.CanReachSeatFromDoors(m_LFHeliAutoGetInSelections.Get(selectionIndex), playerPos, LFHELI_AUTOGETIN_REACH_DISTANCE))
                reachAny = true;
        }

        int crewIndex = heli.CrewPositionIndex(componentIndex);
        bool occupied = false;
        bool crewCanGetThrough = false;
        bool doorAreaFree = false;
        if (crewIndex >= 0)
        {
            occupied = heli.CrewMember(crewIndex) != null;
            crewCanGetThrough = heli.CrewCanGetThrough(crewIndex);
            doorAreaFree = heli.IsAreaAtDoorFree(crewIndex);
        }

        bool cctCan = false;
        if (getInAction.m_ConditionTarget)
            cctCan = getInAction.m_ConditionTarget.Can(this, getInTarget);

        // ActionCondition is protected (actionbase.c:415). Public Can invokes it
        // after the CCT/CCI gates (actionbase.c:873-917).
        bool actionCan = getInAction.Can(this, getInTarget, null);

        string probeLine = "[LFHELI-GETIN-PROBE] phase=inject-1 attempt=" + m_LFHeliAutoGetInAttempts.ToString();
        probeLine = probeLine + " can=" + actionCan.ToString() + " reachAny=" + reachAny.ToString() + " occupied=" + occupied.ToString();
        probeLine = probeLine + " crewCanGetThrough=" + crewCanGetThrough.ToString() + " doorAreaFree=" + doorAreaFree.ToString() + " cct=" + cctCan.ToString();
        probeLine = probeLine + " doorDistXZ=" + LFHeliAutoGetInFloatText(doorDistXZ);
        Print(probeLine);

        probeLine = "[LFHELI-GETIN-PROBE] phase=inject-2 attempt=" + m_LFHeliAutoGetInAttempts.ToString();
        probeLine = probeLine + " ci=" + componentIndex.ToString() + " crew=" + crewIndex.ToString();
        probeLine = probeLine + " distXZ=" + LFHeliAutoGetInFloatText(planarDelta.Length()) + " dist3d=" + LFHeliAutoGetInFloatText(vector.Distance(playerPos, heliPos));
        probeLine = probeLine + " selectionCount=" + m_LFHeliAutoGetInSelections.Count().ToString();
        Print(probeLine);

        probeLine = "[LFHELI-GETIN-PROBE] phase=inject-3 attempt=" + m_LFHeliAutoGetInAttempts.ToString();
        probeLine = probeLine + " playerPos=" + LFHeliAutoGetInVectorText(playerPos) + " heliPos=" + LFHeliAutoGetInVectorText(heliPos);
        Print(probeLine);

        probeLine = "[LFHELI-GETIN-PROBE] phase=inject-4 attempt=" + m_LFHeliAutoGetInAttempts.ToString();
        probeLine = probeLine + " cursor=" + LFHeliAutoGetInVectorText(getInTarget.GetCursorHitPos()) + " heliOri=" + LFHeliAutoGetInVectorText(heliOri);
        Print(probeLine);

        probeLine = "[LFHELI-GETIN-PROBE] phase=inject-5 attempt=" + m_LFHeliAutoGetInAttempts.ToString();
        probeLine = probeLine + " heliType=" + LFHeliAutoGetInClip(heli.GetType(), 32);
        probeLine = probeLine + " pitch=" + LFHeliAutoGetInFloatText(heliOri[1]) + " roll=" + LFHeliAutoGetInFloatText(heliOri[2]);
        Print(probeLine);

        for (selectionIndex = 0; selectionIndex < m_LFHeliAutoGetInSelections.Count(); selectionIndex++)
        {
            string selection = m_LFHeliAutoGetInSelections.Get(selectionIndex);
            bool selectionReach = heli.CanReachSeatFromDoors(selection, playerPos, LFHELI_AUTOGETIN_REACH_DISTANCE);
            probeLine = "[LFHELI-GETIN-PROBE] phase=inject-6 attempt=" + m_LFHeliAutoGetInAttempts.ToString();
            probeLine = probeLine + " seq=" + (selectionIndex + 1).ToString() + "/" + m_LFHeliAutoGetInSelections.Count().ToString();
            probeLine = probeLine + " selection=" + LFHeliAutoGetInClip(selection, 64) + " reachable=" + selectionReach.ToString();
            Print(probeLine);
        }
    }

    protected void LFHeliAutoGetInRequestPlace(LFHeli_Base heli, int componentIndex, string doorPoint, vector doorPos, float doorDistXZ)
    {
        int netLow;
        int netHigh;
        ScriptRPC rpc;
        string placeLine;

        heli.GetNetworkID(netLow, netHigh);
        m_LFHeliAutoGetInPlaceRequested = true;

        placeLine = "[LFHELI-AUTOGETIN] placing wait=5/5 attempts=" + m_LFHeliAutoGetInAttempts.ToString();
        placeLine = placeLine + " doorPoint=" + LFHeliAutoGetInClip(doorPoint, 32) + " doorDistXZ=" + LFHeliAutoGetInFloatText(doorDistXZ);
        Print(placeLine);
        placeLine = "[LFHELI-AUTOGETIN] placing-pos wait=5/5 attempts=" + m_LFHeliAutoGetInAttempts.ToString();
        placeLine = placeLine + " before=" + LFHeliAutoGetInVectorText(GetPosition()) + " doorPos=" + LFHeliAutoGetInVectorText(doorPos);
        Print(placeLine);

        rpc = new ScriptRPC;
        rpc.Write(netLow);
        rpc.Write(netHigh);
        rpc.Write(componentIndex);
        rpc.Send(this, LFHELI_RPC_AUTOGETIN_PLACE_REQUEST, true, null);
    }
#endif

#ifdef SERVER
#ifdef DIAG
    protected void LFHeliAutoGetInRejectPlace(string reason)
    {
        string rejectLine = "[LFHELI-AUTOGETIN] place rejected reason=" + LFHeliAutoGetInClip(reason, 32);
        Print(rejectLine);
    }

    protected void LFHeliAutoGetInHandlePlaceRequest(PlayerIdentity sender, ParamsReadContext ctx)
    {
        int netLow;
        int netHigh;
        int componentIndex;
        Object resolvedObject;
        LFHeli_Base heli;
        PlayerIdentity playerIdentity;
        string doorPoint;
        string selection;
        vector doorPos;
        vector beforePos;
        vector afterPos;
        int selectionIndex;
        bool hasDoorPoint = false;
        string value;

        if (!GetGame().IsDedicatedServer())
        {
            LFHeliAutoGetInRejectPlace("not_dedicated");
            return;
        }
        if (!GetGame().CommandlineGetParam("lfheliCellSpawn", value))
        {
            LFHeliAutoGetInRejectPlace("not_armed");
            return;
        }
        if (m_LFHeliAutoGetInServerPlaced)
        {
            if (GetCommand_Vehicle() || GetGame().GetTickTime() - m_LFHeliAutoGetInServerPlacedAt < LFHELI_AUTOGETIN_PLACE_COOLDOWN_S)
            {
                LFHeliAutoGetInRejectPlace("already_placed");
                return;
            }
            m_LFHeliAutoGetInServerPlaced = false;
            Print("[LFHELI-AUTOGETIN] place re-armed (cooldown elapsed, player on foot)");
        }
        if (!sender)
        {
            LFHeliAutoGetInRejectPlace("no_sender");
            return;
        }

        playerIdentity = GetIdentity();
        if (!playerIdentity || playerIdentity.GetId() != sender.GetId())
        {
            LFHeliAutoGetInRejectPlace("identity");
            return;
        }
        if (!ctx.Read(netLow) || !ctx.Read(netHigh) || !ctx.Read(componentIndex))
        {
            LFHeliAutoGetInRejectPlace("payload");
            return;
        }
        if (!IsAlive() || IsUnconscious() || GetCommand_Vehicle())
        {
            LFHeliAutoGetInRejectPlace("player_state");
            return;
        }
        if (componentIndex < 0 || componentIndex >= 400)
        {
            LFHeliAutoGetInRejectPlace("component_range");
            return;
        }

        resolvedObject = GetGame().GetObjectByNetworkId(netLow, netHigh);
        // IsKindOf: the F1 batch variants (LFHeli_OH1_T01..) inherit LFHeli_OH1;
        // an exact GetType match rejected every variant with "vehicle".
        if (!Class.CastTo(heli, resolvedObject) || !heli.IsKindOf("LFHeli_OH1"))
        {
            LFHeliAutoGetInRejectPlace("vehicle");
            return;
        }
        if (vector.Distance(GetPosition(), heli.GetPosition()) > LFHELI_AUTOGETIN_SERVER_MAX_DISTANCE)
        {
            LFHeliAutoGetInRejectPlace("vehicle_distance");
            return;
        }
        if (heli.CrewPositionIndex(componentIndex) != 0 || heli.CrewMember(0) != null)
        {
            LFHeliAutoGetInRejectPlace("seat");
            return;
        }

        LFHeliAutoGetInEnsureBuffers();
        m_LFHeliAutoGetInSelections.Clear();
        heli.GetActionComponentNameList(componentIndex, m_LFHeliAutoGetInSelections);
        for (selectionIndex = 0; selectionIndex < m_LFHeliAutoGetInSelections.Count(); selectionIndex++)
        {
            selection = m_LFHeliAutoGetInSelections.Get(selectionIndex);
            if (LFHeliAutoGetInResolveDoorPoint(heli, selection, doorPoint, doorPos))
            {
                hasDoorPoint = true;
                break;
            }
        }
        if (!hasDoorPoint)
        {
            LFHeliAutoGetInRejectPlace("door_point");
            return;
        }

        beforePos = GetPosition();
        // ModelToWorld returns the memory-point height, while SetPosition places the player's feet.
        // Preserve the real door XZ and ground only Y so the client does not enter the fall command.
        doorPos[1] = GetGame().SurfaceY(doorPos[0], doorPos[2]);
        SetPosition(doorPos);
        afterPos = GetPosition();
        m_LFHeliAutoGetInServerPlaced = true;
        m_LFHeliAutoGetInServerPlacedAt = GetGame().GetTickTime();

        string placeLine = "[LFHELI-AUTOGETIN] placed doorPoint=" + LFHeliAutoGetInClip(doorPoint, 32);
        Print(placeLine);
        placeLine = "[LFHELI-AUTOGETIN] placed-pos before=" + LFHeliAutoGetInVectorText(beforePos) + " after=" + LFHeliAutoGetInVectorText(afterPos);
        Print(placeLine);
    }
#endif
#endif

#ifdef DIAG
    protected void LFHeliAutoGetInTick()
    {
        int i;
        int c;
        int selectionIndex;
        Object obj;
        LFHeli_Base candidateHeli;
        LFHeli_Base heli;
        float candidateDistanceSq;
        float closestDistanceSq;
        float doorDistXZ;
        int componentIndex;
        string selection;
        string candidateDoorPoint;
        string doorPoint;
        vector candidateDoorPos;
        vector doorPos;
        vector doorDelta;
        bool selectionReach;
        bool reachAny;
        bool hasDoorPoint;
        ActionManagerClient actionManager;
        ActionBase getInAction;
        ActionTarget getInTarget;
        int currentCommandId;
        bool actionPossible;
        bool actionRunning;
        bool inputReady;
        bool actionCan;
        string waitLine;

        if (m_LFHeliAutoGetInDone)
            return;

        m_LFHeliAutoGetInTicks = m_LFHeliAutoGetInTicks + 1;
        if (GetCommand_Vehicle())
        {
            Print("[LFHELI-AUTOGETIN] seated attempt=" + m_LFHeliAutoGetInAttempts.ToString() + " ticks=" + m_LFHeliAutoGetInTicks.ToString());
            m_LFHeliAutoGetInDone = true;
            return;
        }

        if (IsAlive())
        {
            LFHeliAutoGetInEnsureBuffers();
            m_LFHeliAutoGetInObjects.Clear();
            m_LFHeliAutoGetInProxyCargos.Clear();
            GetGame().GetObjectsAtPosition3D(GetPosition(), LFHELI_AUTOGETIN_SEARCH_RADIUS, m_LFHeliAutoGetInObjects, m_LFHeliAutoGetInProxyCargos);

            heli = null;
            closestDistanceSq = 0;
            for (i = 0; i < m_LFHeliAutoGetInObjects.Count(); i = i + 1)
            {
                obj = m_LFHeliAutoGetInObjects[i];
                // IsKindOf: batch variants inherit LFHeli_OH1; the exact match
                // skipped them and the pilot never had a target to walk to.
                if (!obj || !obj.IsKindOf("LFHeli_OH1"))
                    continue;

                candidateHeli = null;
                if (!Class.CastTo(candidateHeli, obj))
                    continue;

                candidateDistanceSq = vector.DistanceSq(GetPosition(), candidateHeli.GetPosition());
                if (!heli || candidateDistanceSq < closestDistanceSq)
                {
                    heli = candidateHeli;
                    closestDistanceSq = candidateDistanceSq;
                }
            }

            if (heli)
            {
                Print("[LFHELI-AUTOGETIN] target=" + heli.GetPosition().ToString());
                componentIndex = -1;
                for (c = 0; c < 400; c = c + 1)
                {
                    if (heli.CrewPositionIndex(c) == 0)
                    {
                        componentIndex = c;
                        break;
                    }
                }

                if (componentIndex < 0)
                {
                    Print("[LFHELI-AUTOGETIN] no component maps to crew 0 yet");
                }
                else
                {
                    m_LFHeliAutoGetInSelections.Clear();
                    heli.GetActionComponentNameList(componentIndex, m_LFHeliAutoGetInSelections);
                    reachAny = false;
                    hasDoorPoint = false;
                    doorPoint = "";
                    doorPos = vector.Zero;

                    for (selectionIndex = 0; selectionIndex < m_LFHeliAutoGetInSelections.Count(); selectionIndex++)
                    {
                        selection = m_LFHeliAutoGetInSelections.Get(selectionIndex);
                        selectionReach = heli.CanReachSeatFromDoors(selection, GetPosition(), LFHELI_AUTOGETIN_REACH_DISTANCE);
                        if (LFHeliAutoGetInResolveDoorPoint(heli, selection, candidateDoorPoint, candidateDoorPos))
                        {
                            if (!hasDoorPoint || selectionReach)
                            {
                                doorPoint = candidateDoorPoint;
                                doorPos = candidateDoorPos;
                                hasDoorPoint = true;
                            }
                        }
                        if (selectionReach)
                            reachAny = true;
                    }

                    if (!hasDoorPoint)
                    {
                        Print("[LFHELI-AUTOGETIN] no real door point ci=" + componentIndex.ToString() + " ticks=" + m_LFHeliAutoGetInTicks.ToString());
                    }
                    else
                    {
                        doorDelta = GetPosition() - doorPos;
                        doorDelta[1] = 0;
                        doorDistXZ = doorDelta.Length();

                        if (!reachAny)
                        {
                            m_LFHeliAutoGetInWaitTicks = m_LFHeliAutoGetInWaitTicks + 1;
                            waitLine = "[LFHELI-AUTOGETIN] waiting wait=" + m_LFHeliAutoGetInWaitTicks.ToString() + "/5 attempts=" + m_LFHeliAutoGetInAttempts.ToString();
                            waitLine = waitLine + " doorDistXZ=" + LFHeliAutoGetInFloatText(doorDistXZ) + " max=1";
                            Print(waitLine);

                            if (m_LFHeliAutoGetInWaitTicks >= LFHELI_AUTOGETIN_PLACE_WAIT_TICKS && !m_LFHeliAutoGetInPlaceRequested)
                                LFHeliAutoGetInRequestPlace(heli, componentIndex, doorPoint, doorPos, doorDistXZ);
                        }
                        else
                        {
                            actionManager = ActionManagerClient.Cast(GetActionManager());
                            getInAction = ActionManagerBase.GetAction(ActionGetInTransport);
                            if (!actionManager || !getInAction)
                            {
                                Print("[LFHELI-AUTOGETIN] inject blocked am=" + (actionManager != null).ToString() + " action=" + (getInAction != null).ToString());
                            }
                            else
                            {
                                // The cursor uses the same real door point as the reach gate;
                                // CCTCursorNoRuinCheck measures cursorHitPos (cct...c:27-33).
                                getInTarget = new ActionTarget(heli, null, componentIndex, doorPos, -1);
                                currentCommandId = GetCurrentCommandID();
                                actionPossible = actionManager.ActionPossibilityCheck(currentCommandId);
                                actionRunning = actionManager.GetRunningAction() != null;
                                inputReady = ScriptInputUserData.CanStoreInputUserData();
                                actionCan = getInAction.Can(this, getInTarget, null);
                                if (!actionPossible || actionRunning || !inputReady || !actionCan)
                                {
                                    waitLine = "[LFHELI-AUTOGETIN] waiting-action attempts=" + m_LFHeliAutoGetInAttempts.ToString();
                                    waitLine = waitLine + " command=" + currentCommandId.ToString() + " possible=" + actionPossible.ToString();
                                    waitLine = waitLine + " running=" + actionRunning.ToString() + " inputReady=" + inputReady.ToString();
                                    waitLine = waitLine + " can=" + actionCan.ToString() + " doorDistXZ=" + LFHeliAutoGetInFloatText(doorDistXZ);
                                    Print(waitLine);
                                }
                                else
                                {
                                    m_LFHeliAutoGetInAttempts = m_LFHeliAutoGetInAttempts + 1;
                                    LFHeliAutoGetInProbe(heli, getInAction, getInTarget, componentIndex, doorDistXZ);
                                    Print("[LFHELI-AUTOGETIN] inject ci=" + componentIndex.ToString() + " attempt=" + m_LFHeliAutoGetInAttempts.ToString());
                                    actionManager.PerformActionStart(getInAction, getInTarget, null);
                                }
                            }
                        }
                    }
                }
            }
        }

        if (m_LFHeliAutoGetInTicks >= LFHELI_AUTOGETIN_MAX_TICKS || m_LFHeliAutoGetInAttempts >= 30)
        {
            Print("[LFHELI-AUTOGETIN] exhausted ticks=" + m_LFHeliAutoGetInTicks.ToString() + " attempts=" + m_LFHeliAutoGetInAttempts.ToString());
            m_LFHeliAutoGetInDone = true;
            return;
        }

        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHeliAutoGetInTick, 2000, false);
    }
#endif
#ifdef DIAG
    protected ref ActionTarget m_LFHeliScriptedGetOutTarget;
    protected LFHeli_Base m_LFHeliScriptedGetOutHeli;
    protected string m_LFHeliScriptedGetOutLastReason;

    void LFHeliAutoGetInRearm()
    {
        if (GetGame().GetPlayer() != this)
            return;

        m_LFHeliAutoGetInDone = false;
        m_LFHeliAutoGetInStarted = false;
        m_LFHeliAutoGetInPlaceRequested = false;
        // Server-side already-placed is not rearmed; re-entry needs the player
        // within 1 m of the door, which holds when the heli is down where it left.
        m_LFHeliAutoGetInServerPlaced = false;
        m_LFHeliAutoGetInTicks = 0;
        m_LFHeliAutoGetInWaitTicks = 0;
        m_LFHeliAutoGetInAttempts = 0;
        Print("[LFHELI-AUTOGETIN] rearm");
        LFHeliAutoGetInStart();
    }

    bool LFHeliScriptedGetOut(LFHeli_Base heli)
    {
        ActionManagerClient am;
        ActionBase getOut;
        int currentCommandId;
        bool possible;
        bool running;
        bool inputReady;
        bool actionCan;
        string line;
        string reason;

        if (GetGame().GetPlayer() != this)
            return false;

        am = ActionManagerClient.Cast(GetActionManager());
        getOut = ActionManagerBase.GetAction(ActionGetOutTransport);
        currentCommandId = GetCurrentCommandID();
        possible = false;
        running = false;
        inputReady = false;
        actionCan = false;
        reason = "";

        if (!heli)
            reason = "no-heli";
        else if (!am)
            reason = "no-am";
        else if (!getOut)
            reason = "no-action";
        else
        {
            if (!m_LFHeliScriptedGetOutTarget || m_LFHeliScriptedGetOutHeli != heli)
            {
                m_LFHeliScriptedGetOutTarget = new ActionTarget(heli, null, -1, vector.Zero, -1);
                m_LFHeliScriptedGetOutHeli = heli;
            }
            possible = am.ActionPossibilityCheck(currentCommandId);
            running = am.GetRunningAction() != null;
            inputReady = ScriptInputUserData.CanStoreInputUserData();
            actionCan = getOut.Can(this, m_LFHeliScriptedGetOutTarget, null);
            if (!possible)
                reason = "not-possible";
            else if (running)
                reason = "running";
            else if (!inputReady)
                reason = "no-input";
            else if (!actionCan)
                reason = "can-false";
        }

        if (reason.Length() > 0)
        {
            if (reason != m_LFHeliScriptedGetOutLastReason)
            {
                m_LFHeliScriptedGetOutLastReason = reason;
                line = "[LFHELI-CELL] v=1 side=O ev=getout blocked reason=" + reason;
                Print(line);
            }
            return false;
        }

        am.PerformActionStart(getOut, m_LFHeliScriptedGetOutTarget, null);
        Print("[LFHELI-CELL] v=1 side=O ev=getout injected");
        return true;
    }
#endif
    void LFHeliFLIR_SetSkipOnSelectPlayer(bool skip)
    {
        m_LFHeliFLIRSkipOnSelectPlayer = skip;

#ifndef SERVER
        MissionBaseWorld mission = MissionBaseWorld.Cast(g_Game.GetMission());
        if (mission)
            mission.LFHeliFLIR_SetSkipResetGUI(skip);
#endif
    }

#ifndef SERVER
    // While the sight owns the view, force vanilla's 1st-person vehicle camera so the modded
    // DayZPlayerCamera1stPersonVehicle above gets the update. Without this the picker at
    // dayzplayerimplement.c:2849-2868 can hand the operator the 3rd-person vehicle camera,
    // which is what left the view hanging outside on the FLIR ball.
    override int CameraHandler(int pCameraMode)
    {
        vector eyeWS;
        vector aimWS;

        if (LFHeliFLIRClientSession.LFHeliFLIRViewPose(eyeWS, aimWS))
            return DayZPlayerCameras.DAYZCAMERA_1ST_VEHICLE;
        return super.CameraHandler(pCameraMode);
    }
#endif

    override void OnSelectPlayer()
    {
        string person;

        if (m_LFHeliFLIRSkipOnSelectPlayer)
        {
            m_LFHeliFLIRSkipOnSelectPlayer = false;
            Print("[LFHELI-FLIR-F0] OnSelectPlayer skipped for spectator entry");
            return;
        }

        // G10-0: positive repossess path (skip branch above is enter-only).
        Print("[LFHELI-FLIR-F0] OnSelectPlayer super path (repossess)");
        super.OnSelectPlayer();

#ifdef DIAG
        LFHeliAutoGetInStart();
#endif

        person = "1pp";
        if (IsInThirdPerson())
            person = "3pp";
        Print("[LFHELI-FLIR-F0] OnSelectPlayer after super person=" + person + " alive=" + IsAlive().ToString());
    }

    override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
    {
        super.OnRPC(sender, rpc_type, ctx);

#ifdef SERVER
#ifdef DIAG
        if (rpc_type == LFHELI_RPC_AUTOGETIN_PLACE_REQUEST)
        {
            LFHeliAutoGetInHandlePlaceRequest(sender, ctx);
            return;
        }
#endif
        if (rpc_type == LFHeli_Base.LFHELI_RPC_FLIR_ENTER_REQUEST || rpc_type == LFHeli_Base.LFHELI_RPC_FLIR_EXIT_REQUEST)
        {
            LFHeliFLIRServerSession.Dispatch(this, sender, rpc_type, ctx);
            return;
        }
#else
        if (rpc_type == LFHeli_Base.LFHELI_RPC_FLIR_ENTER_RESULT)
        {
            LFHeliFLIRClientSession.HandleEnterResult(this, ctx);
            return;
        }
        if (rpc_type == LFHeli_Base.LFHELI_RPC_FLIR_FORCE_EXIT)
        {
            LFHeliFLIRClientSession.HandleForceExit(this, ctx);
            return;
        }
        if (rpc_type == LFHeli_Base.LFHELI_RPC_FLIR_EXIT_CONFIRM)
        {
            LFHeliFLIRClientSession.HandleExitConfirm(this, ctx);
            return;
        }
#endif
    }


    // Generic client mount probe: OnCommandVehicleStart fires for every Transport
    // seat, including non-LFHeli vehicles and seats whose config has isDriver = 0.
    override void OnCommandVehicleStart()
    {
        super.OnCommandVehicleStart();

        if (GetGame().IsDedicatedServer())
            return;

        HumanCommandVehicle vehicleCommand = GetCommand_Vehicle();
        if (!vehicleCommand)
            return;

        Transport transport = vehicleCommand.GetTransport();
        if (!transport)
            return;

        int seatIndex = transport.CrewMemberIndex(this);
        string roleLine = "[LFHELI-ROLE] type=" + transport.GetType() + " seat=" + seatIndex.ToString();
        roleLine = roleLine + " owner=" + transport.IsOwner().ToString() + " strategy=" + transport.GetNetworkMoveStrategy().ToString();
        Print(roleLine);
    }

    override void OnVehicleSeatDriverEnter()
    {
        super.OnVehicleSeatDriverEnter();

        if (GetGame().IsDedicatedServer())
            return;

        LFHeli_Base heli;
        if (!Class.CastTo(heli, GetParent()))
            return;

        LFHeliInputs.RegisterClientInputs();
        heli.OwnerRequestTuning();   // refresh the tuning mirror used by client sleep/wake checks
        if (LFHELI_INPUT_EXCLUDE_ENABLED)
        {
            GetGame().GetMission().AddActiveInputExcludes({"lfhelicopter"});
            m_LFHeliInputExcludeActive = true;
        }
    }

    override void OnVehicleSeatDriverLeft()
    {
        super.OnVehicleSeatDriverLeft();

        if (GetGame().IsDedicatedServer())
            return;

        // SF-8 has no owner prediction state to clear. The next entry refreshes
        // the tuning mirror before client sleep/wake checks consume it.
        if (!m_LFHeliInputExcludeActive)
            return;

        GetGame().GetMission().RemoveActiveInputExcludes({"lfhelicopter"});
        m_LFHeliInputExcludeActive = false;
    }

    protected bool m_LFHeliItemAway;    // the item in the hands is put away for the ride

    // The hands of whoever is aboard, on every tick of the ride: some airframes give the variable of
    // LFHeliFreeHands back when somebody moves to another seat.
    override void CommandHandler(float pDt, int pCurrentCommandID, bool pCurrentCommandFinished)
    {
        super.CommandHandler(pDt, pCurrentCommandID, pCurrentCommandFinished);
        bool aboard = pCurrentCommandID == DayZPlayerConstants.COMMANDID_VEHICLE && !pCurrentCommandFinished;
        bool away = aboard && LFHeliItemAway();
        if (away || m_LFHeliItemAway)
            LFHeliFreeHands(away);
    }

    protected bool LFHeliItemAway()
    {
        HumanCommandVehicle ride = GetCommand_Vehicle();
        if (!ride || !LFHeli_Base.Cast(ride.GetTransport()))
            return false;
        return GetItemAccessor().IsItemInHandsHidden();
    }

    // The graph of Survivor Animations takes the left hand of whoever is seated to the item in the hands.
    // In a seat with an animation instance of its own it does it even when that item is put away, and the
    // hand is left in the air. It follows a variable that the mod writes on every tick and that the server
    // sends to everybody else. While the item is away the mod loses the index it writes with, and the
    // variable stays as with no item. The game without that mod has neither the index nor the variable,
    // and it logs an error every time the variable is asked for.
    protected void LFHeliFreeHands(bool free)
    {
        m_LFHeliItemAway = free;
        int index = -2;    // left as it is without the mod
        EnScript.GetClassVar(this, "itemInHandsType", 0, index);
        bool taken = index == -1;
        if (index == -2 || taken == free)
            return;
        int kind = GetAnimInterface().BindVariableInt("ItemInHandsType");
        if (kind == -1)
            return;
        if (!free)
        {
            EnScript.SetClassVar(this, "itemInHandsType", 0, kind);
            return;
        }
        if (index != kind)
            return;
        EnScript.SetClassVar(this, "itemInHandsType", 0, -1);
        AnimSetInt(kind, 0);
    }

    // Called by the helicopter on the clients of everybody else.
    void LFHeliSeatLeft()
    {
        if (!IsAlive())
            return;
        GetItemAccessor().EnableAutoAnimInstUpdateOnHandsChange(true);
        SetAnimationInstanceByName("dz/anims/workspaces/player/player_main/player_main.asi", 0.5);
    }
}
