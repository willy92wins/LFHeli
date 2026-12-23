// Client-only pilot instruments. Geometry is authored on a 1920x1080 canvas
// and scaled uniformly by SafeCanvas so every supported aspect ratio is stable.

class LFHeliHUD
{
    static ref LFHeliHUD s_Instance;
    static bool s_FlightProbesReady;
    static bool s_FlightProbesEnabled;

    static const float DESIGN_W = 1920.0;
    static const float DESIGN_H = 1080.0;
    static const float COMPASS_TEX_W = 2048.0;
    static const float COMPASS_PX_DEG = 5.688889;
    static const float COMPASS_WIN_W = 720.0;
    static const float ALT_TEX_H = 1024.0;
    static const float ALT_PX_M = 2.0;
    static const float ALT_WIN_H = 270.0;
    static const float ALT_MAX_M = 512.0;
    static const float VS_PX_PER_MPS = 13.5;
    static const float VS_MAX_MPS = 10.0;
    static const int FUEL_SEGMENTS = 8;

    static const float WARN_FUEL_FRAC = 0.15;
    static const float WARN_SINK_MPS = -6.0;
    static const float WARN_SINK_AGL_M = 120.0;

    static const int COL_WHITE = 0xEEFFFFFF;
    static const int COL_DIM = 0x8CFFFFFF;
    static const int COL_TRACK = 0x38FFFFFF;
    static const int COL_AMBER = 0xFFEFB93C;
    static const int COL_RED = 0xFFD4241C;
    static const int COL_OFF = 0x57FFFFFF;

    static const float TAU_AGL = 0.12;
    static const float TAU_VS = 0.22;
    static const float TAU_HDG = 0.10;
    static const float TAU_GS = 0.18;
    static const float NUM_REFRESH_S = 0.2;
    static const float PIPPER_RANGE_M = 300.0;
    // The aim ray is re-cast at most this often and only tells how far the boresight
    // meets the world. That distance is eased, so crossing an edge slides the crosshair.
    static const float PIPPER_RAY_INTERVAL_S = 0.05;
    static const float TAU_PIPPER_DEPTH = 0.08;
    // Visible crosshair is top-left POT-padded inside the 256x128 widget
    // (art 144x72, ring/cross at 72,36). Tick must pin THAT point, not
    // widget-box center. Layout rest pose 888,504 already assumed this.
    static const float PIPPER_TEX_W = 256.0;
    static const float PIPPER_TEX_H = 128.0;
    static const float PIPPER_ART_CX = 72.0;
    static const float PIPPER_ART_CY = 36.0;

    static const int AMMO_SEGMENTS = 14;   // two rows of seven: left side above, right side below
    static const int AMMO_ROW = 7;
    static const int WARN_AMMO = 4;

    // Glass-probe screen-space guards. GetScreenPosRelative returns x/y as a
    // 0..1 screen fraction and z as the camera-to-point distance in metres
    // (game.c:967). Both guards exist because the first probe run returned rects
    // clipped against the screen border, which are unusable as a measurement.
    static const float GLASS_MIN_DIST_M = 0.30;   // below this the projection degenerates
    static const float SCREEN_EDGE_EPS = 0.001;   // a coord pinned to a border is a clamped point

    protected Widget m_Root;
    protected Widget m_SafeCanvas;
    protected Widget m_CompassA;
    protected Widget m_CompassB;
    protected Widget m_AltStrip;
    protected Widget m_VsBar;
    protected Widget m_GsFill;
    protected Widget m_FuelIcon;
    protected Widget m_Pipper;
    protected Widget m_AmmoBlock;
    protected TextWidget m_AmmoValue;
    protected TextWidget m_HdgValue;
    protected TextWidget m_AltValue;
    protected TextWidget m_VsValue;
    protected TextWidget m_GsValue;

    protected ref array<Widget> m_MainWidgets;
    protected ref array<Widget> m_SecondaryWidgets;
    protected ref array<Widget> m_TrackWidgets;
    protected ref array<Widget> m_FuelSegs;
    protected ref array<Widget> m_AmmoSegs;

    protected LFHeli_Base m_CurrentHeli;
    protected bool m_Visible;
    protected bool m_Seeded;
    protected bool m_ProbeEmitted;
    protected bool m_GlassProbeEmitted;
    protected bool m_GlassRejectLogged;   // one-shot: report why the glass probe refused
    protected bool m_PipperAlignEmitted;
    protected float m_NumAccum;
    protected float m_Agl;
    protected float m_Vs;
    protected float m_Hdg;
    protected float m_Gs;
    protected float m_FuelFrac;

    protected int m_LastScreenW;
    protected int m_LastScreenH;
    protected int m_LastEngineState;
    protected int m_LastMainColor;
    protected int m_LastVsColor;
    protected int m_LastFuelColor;
    protected int m_LastFuelLit;
    protected int m_LastAglTxt;
    protected int m_LastVsTxt;
    protected int m_LastHdgTxt;
    protected int m_LastGsTxt;
    protected int m_LastVsPx;
    protected int m_LastGsPx;
    protected int m_LastAltPx;
    protected int m_LastCompassPx;
    protected int m_LastAmmoKey;
    protected float m_LastPipperX;
    protected float m_LastPipperY;
    protected int m_LastPipperShown;
    protected float m_PipperRayAccum;
    protected bool m_PipperRayValid;
    protected bool m_PipperRayHit;
    protected float m_PipperNear;      // one over the distance of the last ray
    protected float m_PipperNearNow;   // the same, eased
    protected vector m_PipperEye;      // camera the crosshair was last placed for
    protected vector m_PipperLook;
#ifdef DIAG
    protected int m_AimProbeLeft = -1;
#endif

    static void Init(Widget parent)
    {
        if (s_Instance)
            return;

        s_Instance = new LFHeliHUD(parent);
    }

    static LFHeliHUD Get()
    {
        return s_Instance;
    }

    static void Shutdown()
    {
        if (!s_Instance)
            return;

        s_Instance.ReleaseWidgets();
        s_Instance = null;
    }

    void LFHeliHUD(Widget parent)
    {
        m_MainWidgets = new array<Widget>();
        m_SecondaryWidgets = new array<Widget>();
        m_TrackWidgets = new array<Widget>();
        m_FuelSegs = new array<Widget>();
        m_AmmoSegs = new array<Widget>();
        ResetCache();

        if (!parent || !GetGame() || !GetGame().GetWorkspace())
        {
            Print("[LFHELI-HUD] init failed: HUD parent/workspace unavailable");
            return;
        }

        m_Root = GetGame().GetWorkspace().CreateWidgets(
            "LFHeliCore/gui/layouts/LFHeliHUD.layout", parent);
        if (!m_Root)
        {
            Print("[LFHELI-HUD] init failed: LFHeliHUD.layout could not be created");
            return;
        }

        if (!ResolveWidgets())
        {
            Print("[LFHELI-HUD] init failed: required widget missing");
            ReleaseWidgets();
            return;
        }

        m_Root.Show(false);
        UpdateSafeCanvas(true);
    }

    void ~LFHeliHUD()
    {
        ReleaseWidgets();
    }

    protected bool ResolveWidgets()
    {
        bool ok = true;

        m_SafeCanvas = m_Root.FindAnyWidget("SafeCanvas");
        m_CompassA = m_Root.FindAnyWidget("CompassStripA");
        m_CompassB = m_Root.FindAnyWidget("CompassStripB");
        m_AltStrip = m_Root.FindAnyWidget("AltStrip");
        m_VsBar = m_Root.FindAnyWidget("VsBar");
        m_GsFill = m_Root.FindAnyWidget("GsFill");
        m_FuelIcon = m_Root.FindAnyWidget("FuelIcon");
        m_Pipper = m_Root.FindAnyWidget("Pipper");
        m_HdgValue = TextWidget.Cast(m_Root.FindAnyWidget("HdgValue"));
        m_AltValue = TextWidget.Cast(m_Root.FindAnyWidget("AltValue"));
        m_VsValue = TextWidget.Cast(m_Root.FindAnyWidget("VsValue"));
        m_GsValue = TextWidget.Cast(m_Root.FindAnyWidget("GsValue"));

        if (!m_SafeCanvas || !m_CompassA || !m_CompassB || !m_AltStrip)
            ok = false;
        if (!m_VsBar || !m_GsFill || !m_FuelIcon)
            ok = false;
        if (!m_HdgValue || !m_AltValue || !m_VsValue || !m_GsValue)
            ok = false;
        if (!m_Root.FindAnyWidget("CompassClip") || !m_Root.FindAnyWidget("AltClip"))
            ok = false;

        InsertIfPresent(m_MainWidgets, m_CompassA);
        InsertIfPresent(m_MainWidgets, m_CompassB);
        InsertIfPresent(m_MainWidgets, m_AltStrip);
        InsertIfPresent(m_MainWidgets, m_VsBar);
        InsertIfPresent(m_MainWidgets, m_GsFill);
        InsertIfPresent(m_MainWidgets, m_HdgValue);
        InsertIfPresent(m_MainWidgets, m_AltValue);
        InsertIfPresent(m_MainWidgets, m_GsValue);

        if (!AddNamedWidget(m_MainWidgets, "HdgBox"))
            ok = false;
        if (!AddNamedWidget(m_MainWidgets, "Pipper"))
            ok = false;
        if (!AddNamedWidget(m_MainWidgets, "CompassCaret"))
            ok = false;
        if (!AddNamedWidget(m_MainWidgets, "AltCallout"))
            ok = false;
        if (!AddNamedWidget(m_MainWidgets, "VsZero"))
            ok = false;

        if (!AddNamedWidget(m_SecondaryWidgets, "AltRule"))
            ok = false;
        if (!AddNamedText(m_SecondaryWidgets, "AltUnit"))
            ok = false;
        if (!AddNamedText(m_SecondaryWidgets, "VsMax"))
            ok = false;
        if (!AddNamedText(m_SecondaryWidgets, "VsMin"))
            ok = false;
        if (!AddNamedText(m_SecondaryWidgets, "VsUnit"))
            ok = false;
        if (!AddNamedText(m_SecondaryWidgets, "FuelLabel"))
            ok = false;
        if (!AddNamedText(m_SecondaryWidgets, "GsLabel"))
            ok = false;
        if (!AddNamedText(m_SecondaryWidgets, "GsUnit"))
            ok = false;

        if (!AddNamedWidget(m_TrackWidgets, "VsRule"))
            ok = false;
        if (!AddNamedWidget(m_TrackWidgets, "GsTrack"))
            ok = false;

        ConfigureText(m_HdgValue);
        ConfigureText(m_AltValue);
        ConfigureText(m_VsValue);
        ConfigureText(m_GsValue);

        if (!AddFuelSegment(m_Root.FindAnyWidget("FuelSeg0")))
            ok = false;
        if (!AddFuelSegment(m_Root.FindAnyWidget("FuelSeg1")))
            ok = false;
        if (!AddFuelSegment(m_Root.FindAnyWidget("FuelSeg2")))
            ok = false;
        if (!AddFuelSegment(m_Root.FindAnyWidget("FuelSeg3")))
            ok = false;
        if (!AddFuelSegment(m_Root.FindAnyWidget("FuelSeg4")))
            ok = false;
        if (!AddFuelSegment(m_Root.FindAnyWidget("FuelSeg5")))
            ok = false;
        if (!AddFuelSegment(m_Root.FindAnyWidget("FuelSeg6")))
            ok = false;
        if (!AddFuelSegment(m_Root.FindAnyWidget("FuelSeg7")))
            ok = false;

        if (m_FuelSegs.Count() != FUEL_SEGMENTS)
            ok = false;

        ResolveAmmo();
        return ok;
    }

    // Not required: without its widgets the HUD simply shows no ammunition.
    protected void ResolveAmmo()
    {
        int i;
        string segmentName;
        Widget segment;

        m_AmmoValue = TextWidget.Cast(m_Root.FindAnyWidget("AmmoValue"));
        ConfigureText(m_AmmoValue);
        for (i = 0; i < AMMO_SEGMENTS; i++)
        {
            segmentName = "AmmoSeg" + i.ToString();
            segment = m_Root.FindAnyWidget(segmentName);
            if (segment)
                m_AmmoSegs.Insert(segment);
        }
        if (!m_AmmoValue || m_AmmoSegs.Count() != AMMO_SEGMENTS)
            return;
        AddNamedText(m_SecondaryWidgets, "AmmoLabel");
        m_AmmoBlock = m_Root.FindAnyWidget("AmmoBlock");
    }

    protected bool AddFuelSegment(Widget fuelSegment)
    {
        if (!fuelSegment)
            return false;

        m_FuelSegs.Insert(fuelSegment);
        return true;
    }

    protected void InsertIfPresent(array<Widget> bucket, Widget widget)
    {
        if (widget)
            bucket.Insert(widget);
    }

    protected bool AddNamedWidget(array<Widget> bucket, string widgetName)
    {
        Widget widget = m_Root.FindAnyWidget(widgetName);
        if (!widget)
            return false;

        bucket.Insert(widget);
        return true;
    }

    protected bool AddNamedText(array<Widget> bucket, string widgetName)
    {
        TextWidget text = TextWidget.Cast(m_Root.FindAnyWidget(widgetName));
        if (!text)
            return false;

        ConfigureText(text);
        bucket.Insert(text);
        return true;
    }

    protected void ConfigureText(TextWidget text)
    {
        if (text)
            text.SetShadow(1, 0xBF000000, 1.0, 1.0, 1.0);
    }

    protected void ReleaseWidgets()
    {
        if (m_Root)
        {
            m_Root.Show(false);
            m_Root.Unlink();
        }

        m_Root = null;
        m_SafeCanvas = null;
        m_CompassA = null;
        m_CompassB = null;
        m_AltStrip = null;
        m_VsBar = null;
        m_GsFill = null;
        m_FuelIcon = null;
        m_Pipper = null;
        m_AmmoBlock = null;
        m_AmmoValue = null;
        m_HdgValue = null;
        m_AltValue = null;
        m_VsValue = null;
        m_GsValue = null;
        m_CurrentHeli = null;
        m_Visible = false;
        m_Seeded = false;

        if (m_MainWidgets)
            m_MainWidgets.Clear();
        if (m_SecondaryWidgets)
            m_SecondaryWidgets.Clear();
        if (m_TrackWidgets)
            m_TrackWidgets.Clear();
        if (m_FuelSegs)
            m_FuelSegs.Clear();
        if (m_AmmoSegs)
            m_AmmoSegs.Clear();
    }

    protected void ResetCache()
    {
        m_LastScreenW = -1;
        m_LastScreenH = -1;
        m_LastEngineState = -1;
        m_LastMainColor = 0;
        m_LastVsColor = 0;
        m_LastFuelColor = 0;
        m_LastFuelLit = -1;
        m_LastAglTxt = -99999;
        m_LastVsTxt = -99999;
        m_LastHdgTxt = -99999;
        m_LastGsTxt = -99999;
        m_LastVsPx = -99999;
        m_LastGsPx = -99999;
        m_LastAltPx = -99999;
        m_LastCompassPx = -99999;
        m_LastAmmoKey = -99999;
        m_LastPipperX = -99999;
        m_LastPipperY = -99999;
        m_LastPipperShown = -1;
        m_PipperRayAccum = 0;
        m_PipperRayValid = false;
        m_ProbeEmitted = false;
        m_GlassProbeEmitted = false;
        m_GlassRejectLogged = false;
        m_PipperAlignEmitted = false;
        m_NumAccum = 0;
    }

    bool IsBuilt()
    {
        return m_Root != null;
    }

    void Show(bool visible)
    {
        if (!m_Root || m_Visible == visible)
            return;

        m_Visible = visible;
        if (visible)
            UpdateSafeCanvas(true);
        else
        {
            if (FlightProbesEnabled() && !m_GlassProbeEmitted && m_CurrentHeli && m_CurrentHeli.CrewMember(0) != GetGame().GetPlayer())
                Print("[LFHELI-HUDPREP-INCONCLUSIVE] reason=left-driver-seat-before-valid-1pp-guard");
            m_CurrentHeli = null;
            m_Seeded = false;
            ResetCache();
        }

        m_Root.Show(visible);
    }

    void Tick(LFHeli_Base heli, float dt)
    {
        if (!m_Root || !heli || dt <= 0)
            return;

        if (!m_Seeded || heli != m_CurrentHeli)
            SeedFrom(heli);

        // Any client can see this: the native flag lies on a non-owner proxy and
        // the HUD used to blank out while the engine was clearly running (LF-008).
        bool engineOn = heli.LFHeliEngineOnReplicated();
        int engineState = 0;
        if (engineOn)
            engineState = 1;
        if (engineState != m_LastEngineState)
        {
            m_LastEngineState = engineState;
            m_LastAglTxt = -99999;
            m_LastVsTxt = -99999;
            m_LastHdgTxt = -99999;
            m_LastGsTxt = -99999;
            m_PipperRayValid = false;
            m_NumAccum = NUM_REFRESH_S;
        }

        float rawAgl = heli.LFHeliHudAGL();
        float rawVs = heli.LFHeliHudVerticalSpeed();
        float rawHdg = heli.LFHeliHudHeadingDeg();
        float rawGs = heli.LFHeliHudGroundSpeedKmh();

        float kAgl = Math.Pow(Math.EULER, -dt / TAU_AGL);
        float kVs = Math.Pow(Math.EULER, -dt / TAU_VS);
        float kHdg = Math.Pow(Math.EULER, -dt / TAU_HDG);
        float kGs = Math.Pow(Math.EULER, -dt / TAU_GS);
        m_Agl = rawAgl + (m_Agl - rawAgl) * kAgl;
        m_Vs = rawVs + (m_Vs - rawVs) * kVs;
        m_Gs = rawGs + (m_Gs - rawGs) * kGs;

        float headingDelta = rawHdg - m_Hdg;
        while (headingDelta > 180.0)
            headingDelta = headingDelta - 360.0;
        while (headingDelta < -180.0)
            headingDelta = headingDelta + 360.0;
        m_Hdg = m_Hdg + headingDelta * (1.0 - kHdg);
        NormalizeHeading();

        // Airframes that declare no boresight points (lfheliPipper*MS) have no crosshair.
        bool pipperVisible = false;
        if (engineOn && heli.LFHeliHasPipper())
        {
            MeasurePipper(heli, dt);
            pipperVisible = PlacePipper(heli, "U");
        }
        else
            m_PipperRayValid = false;

        UpdateCompass();
        UpdateAltTape();
        UpdateVsBar();
        ApplyPalette(engineOn);
        ShowPipper(pipperVisible);
        UpdateAmmo(heli, engineOn);
        RunGlassProbe(heli);

        m_NumAccum = m_NumAccum + dt;
        if (m_NumAccum < NUM_REFRESH_S)
            return;

        m_NumAccum = 0;
        m_FuelFrac = Math.Clamp(heli.LFHeliHudFuelFraction(), 0.0, 1.0);
        UpdateSafeCanvas(false);
        UpdateNumbers(engineOn);

        if (LFHeliHUD.FlightProbesEnabled() && !m_ProbeEmitted && m_Visible)
        {
            int probeScreenW;
            int probeScreenH;
            GetScreenSize(probeScreenW, probeScreenH);
            if (probeScreenW > 0 && probeScreenH > 0)
            {
                float probeScale = probeScreenW / DESIGN_W;
                float probeScaleY = probeScreenH / DESIGN_H;
                if (probeScaleY < probeScale)
                    probeScale = probeScaleY;

                float probeCanvasW = DESIGN_W * probeScale;
                float probeCanvasH = DESIGN_H * probeScale;
                float probeCanvasX = (probeScreenW - probeCanvasW) * 0.5;
                float probeCanvasY = (probeScreenH - probeCanvasH) * 0.5;
                Print("[LFHELI-HUDCANVAS] screen=" + probeScreenW + "x" + probeScreenH + " calc=" + probeCanvasX + "," + probeCanvasY + "," + probeCanvasW + "," + probeCanvasH);

                float probeX;
                float probeY;
                float probeW;
                float probeH;
                Widget probeParent = m_Root.GetParent();
                if (probeParent)
                {
                    probeParent.GetScreenPos(probeX, probeY);
                    probeParent.GetScreenSize(probeW, probeH);
                    Print("[LFHELI-HUDCANVAS] parent r=" + probeX + "," + probeY + "," + probeW + "," + probeH + " vis=" + probeParent.IsVisibleHierarchy() + " f=" + probeParent.GetFlags());
                }
                if (m_Root)
                {
                    m_Root.GetScreenPos(probeX, probeY);
                    m_Root.GetScreenSize(probeW, probeH);
                    Print("[LFHELI-HUDCANVAS] root r=" + probeX + "," + probeY + "," + probeW + "," + probeH + " vis=" + m_Root.IsVisibleHierarchy() + " f=" + m_Root.GetFlags());
                }
                if (m_SafeCanvas)
                {
                    m_SafeCanvas.GetScreenPos(probeX, probeY);
                    m_SafeCanvas.GetScreenSize(probeW, probeH);
                    Print("[LFHELI-HUDCANVAS] SafeCanvas r=" + probeX + "," + probeY + "," + probeW + "," + probeH + " vis=" + m_SafeCanvas.IsVisibleHierarchy() + " f=" + m_SafeCanvas.GetFlags());
                }

                TextWidget lbl = TextWidget.Cast(m_Root.FindAnyWidget("GsLabel"));
                if (lbl)
                {
                    lbl.GetScreenPos(probeX, probeY);
                    lbl.GetScreenSize(probeW, probeH);
                    Print("[LFHELI-HUDCANVAS] GsLabel r=" + probeX + "," + probeY + "," + probeW + "," + probeH + " vis=" + lbl.IsVisibleHierarchy() + " f=" + lbl.GetFlags());
                }
                if (m_GsValue)
                {
                    m_GsValue.GetScreenPos(probeX, probeY);
                    m_GsValue.GetScreenSize(probeW, probeH);
                    Print("[LFHELI-HUDCANVAS] GsValue r=" + probeX + "," + probeY + "," + probeW + "," + probeH + " vis=" + m_GsValue.IsVisibleHierarchy() + " f=" + m_GsValue.GetFlags());
                }
                if (m_FuelIcon)
                {
                    m_FuelIcon.GetScreenPos(probeX, probeY);
                    m_FuelIcon.GetScreenSize(probeW, probeH);
                    Print("[LFHELI-HUDCANVAS] FuelIcon r=" + probeX + "," + probeY + "," + probeW + "," + probeH + " vis=" + m_FuelIcon.IsVisibleHierarchy() + " f=" + m_FuelIcon.GetFlags());
                }

                ImageWidget box = ImageWidget.Cast(m_Root.FindAnyWidget("HdgBox"));
                if (box)
                {
                    int imageW;
                    int imageH;
                    box.GetScreenPos(probeX, probeY);
                    box.GetScreenSize(probeW, probeH);
                    box.GetImageSize(0, imageW, imageH);
                    string hdgBoxLine = "[LFHELI-HUDCANVAS] HdgBox r=" + probeX + "," + probeY;
                    hdgBoxLine = hdgBoxLine + "," + probeW + "," + probeH;
                    hdgBoxLine = hdgBoxLine + " vis=" + box.IsVisibleHierarchy();
                    hdgBoxLine = hdgBoxLine + " f=" + box.GetFlags() + " c=" + box.GetColor();
                    hdgBoxLine = hdgBoxLine + " a=" + box.GetAlpha() + " img0=" + imageW + "x" + imageH;
                    Print(hdgBoxLine);
                }
                if (m_HdgValue)
                {
                    string hdgText = "---";
                    if (m_LastHdgTxt >= 0)
                        hdgText = FormatHeading(m_LastHdgTxt);
                    m_HdgValue.GetScreenPos(probeX, probeY);
                    m_HdgValue.GetScreenSize(probeW, probeH);
                    string hdgValueLine = "[LFHELI-HUDCANVAS] HdgValue r=" + probeX + "," + probeY;
                    hdgValueLine = hdgValueLine + "," + probeW + "," + probeH;
                    hdgValueLine = hdgValueLine + " vis=" + m_HdgValue.IsVisibleHierarchy();
                    hdgValueLine = hdgValueLine + " f=" + m_HdgValue.GetFlags() + " c=" + m_HdgValue.GetColor();
                    hdgValueLine = hdgValueLine + " a=" + m_HdgValue.GetAlpha() + " text=" + hdgText;
                    Print(hdgValueLine);
                }

                m_ProbeEmitted = true;
            }
        }
    }

    // The mission tick runs before the simulation, so its hull and its camera are still
    // those of the last picture. Once both have moved on, the crosshair is placed again
    // for the picture about to be drawn. Vanilla places its own crosshair here as well.
    void PostTick()
    {
        if (!m_Root || !m_Visible || !m_CurrentHeli || !m_PipperRayValid)
            return;
        if (GetGame().GetCurrentCameraPosition() == m_PipperEye && GetGame().GetCurrentCameraDirection() == m_PipperLook)
            return;
        ShowPipper(PlacePipper(m_CurrentHeli, "P"));
    }

    // How far the boresight meets the world. One over the distance is what moves the
    // crosshair on the screen, so that is what gets eased.
    protected void MeasurePipper(LFHeli_Base heli, float dt)
    {
        m_PipperRayAccum = m_PipperRayAccum + dt;
        if (!m_PipperRayValid || m_PipperRayAccum >= PIPPER_RAY_INTERVAL_S)
        {
            vector origin;
            vector ahead;
            vector contact;
            heli.LFHeliBoresight(origin, ahead);
            m_PipperRayHit = LFHeli_Base.LFHeliTrace(origin, origin + ahead * PIPPER_RANGE_M, heli, contact);
            m_PipperNear = 1.0 / Math.Max(vector.Distance(origin, contact), 1.0);
            if (!m_PipperRayValid)
                m_PipperNearNow = m_PipperNear;
            m_PipperRayAccum = 0;
            m_PipperRayValid = true;
        }
        m_PipperNearNow = m_PipperNear + (m_PipperNearNow - m_PipperNear) * Math.Pow(Math.EULER, -dt / TAU_PIPPER_DEPTH);
    }

    // Puts the crosshair on the boresight of the hull as it stands now. False when that
    // point is behind the camera.
    protected bool PlacePipper(LFHeli_Base heli, string hook)
    {
        vector origin;
        vector ahead;
        heli.LFHeliBoresight(origin, ahead);
        vector point = origin + ahead * (1.0 / m_PipperNearNow);
        m_PipperEye = GetGame().GetCurrentCameraPosition();
        m_PipperLook = GetGame().GetCurrentCameraDirection();
        vector screen = GetGame().GetScreenPos(point);
        if (screen[2] <= 0)
            return false;

        // Fractions of a pixel are kept: rounded, a slow drift would advance in steps.
        float width;
        float height;
        m_Pipper.GetScreenSize(width, height);
        float x = screen[0] - width * (PIPPER_ART_CX / PIPPER_TEX_W);
        float y = screen[1] - height * (PIPPER_ART_CY / PIPPER_TEX_H);
        if (Math.AbsFloat(x - m_LastPipperX) > 0.02 || Math.AbsFloat(y - m_LastPipperY) > 0.02)
        {
            m_LastPipperX = x;
            m_LastPipperY = y;
            m_Pipper.SetScreenPos(x, y);
        }
        EmitPipperAlignProbe(heli, screen, x, y, width, height, point, m_PipperRayHit);
        EmitAimProbe(hook, origin, ahead, screen);
        return true;
    }

    protected void ShowPipper(bool visible)
    {
        int shown = 0;
        if (visible)
            shown = 1;
        if (shown == m_LastPipperShown)
            return;
        m_LastPipperShown = shown;
        m_Pipper.Show(visible);
    }

    protected void UpdateAmmo(LFHeli_Base heli, bool engineOn)
    {
        if (!m_AmmoBlock)
            return;
        int left;
        int right;
        int perSide;
        bool armed = heli.LFHeliHudAmmo(left, right, perSide) && perSide > 0;
        int key = -1;
        if (armed)
            key = left * 1000 + right * 10;
        if (armed && engineOn)
            key = key + 1;
        if (key == m_LastAmmoKey)
            return;
        m_LastAmmoKey = key;
        m_AmmoBlock.Show(armed);
        if (!armed)
            return;

        int total = left + right;
        int onColor = COL_OFF;
        int offColor = COL_OFF;
        if (engineOn)
        {
            onColor = COL_WHITE;
            offColor = COL_TRACK;
            if (total <= WARN_AMMO)
                onColor = COL_AMBER;
            if (total == 0)
                onColor = COL_RED;
        }
        m_AmmoValue.SetText(total.ToString());
        m_AmmoValue.SetColor(onColor);
        PaintAmmoRow(0, left, perSide, onColor, offColor);
        PaintAmmoRow(AMMO_ROW, right, perSide, onColor, offColor);
    }

    protected void PaintAmmoRow(int first, int count, int full, int onColor, int offColor)
    {
        int lit = Math.Ceil(count * AMMO_ROW / (full * 1.0));
        int i;
        for (i = 0; i < AMMO_ROW; i++)
        {
            if (i < lit)
                m_AmmoSegs.Get(first + i).SetColor(onColor);
            else
                m_AmmoSegs.Get(first + i).SetColor(offColor);
        }
    }

    // One line per placement: hook (U mission tick, P after the simulation), clock,
    // camera, boresight and where the crosshair went. Opt-in, for a limited run.
    protected void EmitAimProbe(string hook, vector origin, vector ahead, vector screen)
    {
#ifdef DIAG
        string value;
        if (m_AimProbeLeft == -1)
        {
            m_AimProbeLeft = 0;
            if (GetGame().CommandlineGetParam("lfheliAimProbe", value))
                m_AimProbeLeft = 24000;
        }
        if (m_AimProbeLeft <= 0)
            return;
        m_AimProbeLeft = m_AimProbeLeft - 1;
        string line = "[LFHELI-AIM] " + hook + " " + GetGame().GetTickTime().ToString();
        line = line + " " + m_PipperEye.ToString(false) + " " + m_PipperLook.ToString(false);
        line = line + " " + origin.ToString(false) + " " + ahead.ToString(false);
        line = line + " " + screen.ToString(false) + " " + m_PipperNear.ToString();
        Print(line);
#endif
    }

    // Diagnostic probes are opt-in: the bench launches the client with
    // -lfheliFlightProbes and no production tool parses these labels. Resolved
    // once on first use, same pattern as LFHeli_Base's flight probes.
    static bool FlightProbesEnabled()
    {
        if (!s_FlightProbesReady)
        {
            s_FlightProbesReady = true;
#ifdef DIAG
            string probeCliValue;
            if (GetGame())
                s_FlightProbesEnabled = GetGame().CommandlineGetParam("lfheliFlightProbes", probeCliValue);
#endif
        }
        return s_FlightProbesEnabled;
    }

    protected void EmitPipperAlignProbe(LFHeli_Base heli, vector aimScreen, float widgetX, float widgetY, float widgetW, float widgetH, vector impactPoint, bool impactHit)
    {
        if (!LFHeliHUD.FlightProbesEnabled())
            return;

        if (m_PipperAlignEmitted || !m_Visible)
            return;

        // No declared boresight on this airframe: nothing to align.
        if (!heli.LFHeliHasPipper())
            return;

        float artX = widgetX + widgetW * (PIPPER_ART_CX / PIPPER_TEX_W);
        float artY = widgetY + widgetH * (PIPPER_ART_CY / PIPPER_TEX_H);
        vector noseScreen = GetGame().GetScreenPos(heli.ModelToWorld(heli.LFHeliPipperNoseMS()));
        vector tailScreen = GetGame().GetScreenPos(heli.ModelToWorld(heli.LFHeliPipperTailMS()));
        int hitValue = 0;
        if (impactHit)
            hitValue = 1;
        string pipperLine = "[LFHELI-PIPPER] aim=" + aimScreen.ToString() + " art=" + artX.ToString();
        pipperLine = pipperLine + "," + artY.ToString() + " widget=" + widgetX.ToString();
        pipperLine = pipperLine + "," + widgetY.ToString() + " size=" + widgetW.ToString();
        pipperLine = pipperLine + "x" + widgetH.ToString() + " nose=" + noseScreen.ToString();
        pipperLine = pipperLine + " tail=" + tailScreen.ToString() + " impact=" + impactPoint.ToString();
        pipperLine = pipperLine + " hit=" + hitValue.ToString();
        Print(pipperLine);
        m_PipperAlignEmitted = true;
    }

    protected void RunGlassProbe(LFHeli_Base heli)
    {
        if (!LFHeliHUD.FlightProbesEnabled())
            return;

        if (m_GlassProbeEmitted || !m_Visible || heli.CrewMember(0) != GetGame().GetPlayer())
            return;

        // The camera box used to return SILENTLY. That is why the 2026-08-04 run
        // produced neither a probe nor a rejection: the reporting added later sat
        // BELOW this guard, so the most likely cause could never be reported.
        // Same failure mode as LogCrewGeometry: a probe that never fires is a
        // guard placement problem, not an insufficient probe.
        // Box RE-CUT 2026-08-05 from measured data, not guessed. The original box
        // was authored for a 1PP cockpit eye and could never fire: the reject line
        // reported camMS=<-0.93, 1.61, +2.84> with okX=false okZ=false - a 3PP
        // camera sitting BEHIND the airframe (nose at -Z) and ~1 m off centreline.
        // The glass is still visible from there, so camera POSITION stops being the
        // quality gate; the projection guards below (minimum standoff + clamped
        // coordinate rejection) are what decide whether a rect is usable.
        vector camMS = heli.WorldToModel(GetGame().GetCurrentCameraPosition());
        bool camX = Math.AbsFloat(camMS[0]) < 2.5;
        bool camY = camMS[1] >= 0.5 && camMS[1] <= 3.5;
        bool camZ = camMS[2] >= -3.7 && camMS[2] <= 6.0;
        if (!camX || !camY || !camZ)
        {
            // One-shot, and it reports WHICH axis failed plus where the camera
            // actually is, so the box can be re-cut from data instead of guessed.
            if (!m_GlassRejectLogged)
            {
                m_GlassRejectLogged = true;
                Print("[LFHELI-HUDPREP-REJECT] why=camera_box camMS=" + camMS.ToString() + " okX=" + camX.ToString() + " okY=" + camY.ToString() + " okZ=" + camZ.ToString());
            }
            return;
        }

        vector glassCenter = GetGame().GetScreenPosRelative(heli.ModelToWorld("0.000000 0.318555 -1.286951"));
        vector glassTopLeft = GetGame().GetScreenPosRelative(heli.ModelToWorld("-0.483000 0.834555 -1.286951"));
        vector glassBottomRight = GetGame().GetScreenPosRelative(heli.ModelToWorld("0.483000 -0.197445 -1.286951"));
        // Two rejection families, reported rather than silent: a refusal that
        // looks identical to "the probe never ran" costs a whole test session.
        // (a) minimum standoff - subsumes the old behind-camera test, since z is
        // a distance and the previous "<= 0" could never fire. (b) any corner
        // clamped to a screen border makes the rect a lie, not a measurement.
        string reject = "";
        if (glassCenter[2] < GLASS_MIN_DIST_M)
            reject = "near_center";
        else if (glassTopLeft[2] < GLASS_MIN_DIST_M)
            reject = "near_tl";
        else if (glassBottomRight[2] < GLASS_MIN_DIST_M)
            reject = "near_br";
        else if (IsProjectionClamped(glassCenter))
            reject = "clamped_center";
        else if (IsProjectionClamped(glassTopLeft))
            reject = "clamped_tl";
        else if (IsProjectionClamped(glassBottomRight))
            reject = "clamped_br";

        float rectWidth = Math.AbsFloat(glassBottomRight[0] - glassTopLeft[0]);
        float rectHeight = Math.AbsFloat(glassBottomRight[1] - glassTopLeft[1]);
        if (reject == "" && rectWidth * rectHeight <= 0)
            reject = "degenerate_rect";

        if (reject != "")
        {
            if (!m_GlassRejectLogged)
            {
                m_GlassRejectLogged = true;
                Print("[LFHELI-HUDPREP-REJECT] why=" + reject + " camMS=" + camMS.ToString() + " c=" + glassCenter.ToString() + " tl=" + glassTopLeft.ToString() + " br=" + glassBottomRight.ToString());
            }
            return;
        }

        vector seatRef = heli.GetMemoryPointPos("pos_driver");
        Print("[LFHELI-HUDPREP-P1] camMS=" + camMS.ToString() + " seatRef=" + seatRef.ToString());
        Print("[LFHELI-HUDPREP-P2] glass=" + glassCenter.ToString() + " tl=" + glassTopLeft.ToString() + " br=" + glassBottomRight.ToString());
        m_GlassProbeEmitted = true;
    }

    // GetScreenPosRelative clamps an off-screen point into the 0..1 range, so a
    // coordinate sitting on a border means "clipped", not "at the edge". Emitting
    // one produced the truncated P1/P2 rects of the first probe run.
    protected bool IsProjectionClamped(vector screenPos)
    {
        if (screenPos[0] <= SCREEN_EDGE_EPS)
            return true;
        if (screenPos[0] >= 1.0 - SCREEN_EDGE_EPS)
            return true;
        if (screenPos[1] <= SCREEN_EDGE_EPS)
            return true;
        if (screenPos[1] >= 1.0 - SCREEN_EDGE_EPS)
            return true;
        return false;
    }

    protected void SeedFrom(LFHeli_Base heli)
    {
        m_CurrentHeli = heli;
        m_Agl = heli.LFHeliHudAGL();
        m_Vs = heli.LFHeliHudVerticalSpeed();
        m_Hdg = heli.LFHeliHudHeadingDeg();
        m_Gs = heli.LFHeliHudGroundSpeedKmh();
        m_FuelFrac = Math.Clamp(heli.LFHeliHudFuelFraction(), 0.0, 1.0);
        NormalizeHeading();
        ResetCache();
        m_NumAccum = NUM_REFRESH_S;
        m_Seeded = true;
    }

    protected void NormalizeHeading()
    {
        while (m_Hdg < 0)
            m_Hdg = m_Hdg + 360.0;
        while (m_Hdg >= 360.0)
            m_Hdg = m_Hdg - 360.0;
    }

    protected void UpdateSafeCanvas(bool force)
    {
        if (!m_SafeCanvas)
            return;

        int screenW;
        int screenH;
        GetScreenSize(screenW, screenH);
        if (screenW <= 0 || screenH <= 0)
            return;
        bool screenChanged = screenW != m_LastScreenW || screenH != m_LastScreenH;
        if (!force && !screenChanged)
            return;
        if (screenChanged)
            m_ProbeEmitted = false;

        m_LastScreenW = screenW;
        m_LastScreenH = screenH;
        // The pipper is a proportional child of SafeCanvas and moves with it, so
        // its cached screen position and shown state are stale after a relayout.
        m_LastPipperX = -99999;
        m_LastPipperY = -99999;
        m_LastPipperShown = -1;

        // Fit the 16:9 canvas inside the ROOT PARENT rect, not the screen: the
        // vanilla HUD frame is a 90% centered panel that clips children, so a
        // screen-fitted canvas bleeds into the clipped margin and loses its left
        // column (SF-5; HUDCANVAS probe: parent r=96,54,1728,972 vs canvas
        // 0,0,1920,1080). Falls back to the screen rect when no parent exists.
        float frameX = 0;
        float frameY = 0;
        float frameW = screenW;
        float frameH = screenH;
        Widget rootParent;
        if (m_Root)
            rootParent = m_Root.GetParent();
        if (rootParent)
        {
            rootParent.GetScreenPos(frameX, frameY);
            rootParent.GetScreenSize(frameW, frameH);
        }
        if (frameW <= 0 || frameH <= 0)
        {
            frameX = 0;
            frameY = 0;
            frameW = screenW;
            frameH = screenH;
        }

        float scale = frameW / DESIGN_W;
        float scaleY = frameH / DESIGN_H;
        if (scaleY < scale)
            scale = scaleY;

        float canvasW = DESIGN_W * scale;
        float canvasH = DESIGN_H * scale;
        float canvasX = frameX + (frameW - canvasW) * 0.5;
        float canvasY = frameY + (frameH - canvasH) * 0.5;
        m_SafeCanvas.SetScreenPos(canvasX, canvasY);
        m_SafeCanvas.SetScreenSize(canvasW, canvasH);
    }

    protected void UpdateCompass()
    {
        float offset = -(m_Hdg * COMPASS_PX_DEG) + (COMPASS_WIN_W * 0.5);
        while (offset > 0)
            offset = offset - COMPASS_TEX_W;
        while (offset <= -COMPASS_TEX_W)
            offset = offset + COMPASS_TEX_W;

        int px = Math.Round(offset);
        if (px == m_LastCompassPx)
            return;

        m_LastCompassPx = px;
        m_CompassA.SetPos(px / COMPASS_WIN_W, 0);
        m_CompassB.SetPos((px + COMPASS_TEX_W) / COMPASS_WIN_W, 0);
    }

    protected void UpdateAltTape()
    {
        float agl = Math.Clamp(m_Agl, 0.0, ALT_MAX_M);
        float textureY = ALT_TEX_H - (agl * ALT_PX_M);
        float offset = (ALT_WIN_H * 0.5) - textureY;
        int px = Math.Round(offset);
        if (px == m_LastAltPx)
            return;

        m_LastAltPx = px;
        m_AltStrip.SetPos(0, px / ALT_WIN_H);
    }

    protected void UpdateVsBar()
    {
        float vs = Math.Clamp(m_Vs, -VS_MAX_MPS, VS_MAX_MPS);
        int heightPx = Math.Round(Math.AbsFloat(vs) * VS_PX_PER_MPS);
        if (heightPx < 1)
            heightPx = 1;

        int topPx = 865;
        if (vs > 0)
            topPx = 865 - heightPx;
        int key = topPx * 1000 + heightPx;
        if (key == m_LastVsPx)
            return;

        m_LastVsPx = key;
        m_VsBar.SetPos(554.0 / DESIGN_W, topPx / DESIGN_H);
        m_VsBar.SetSize(9.0 / DESIGN_W, heightPx / DESIGN_H);
    }

    protected void UpdateNumbers(bool engineOn)
    {
        if (!engineOn)
        {
            if (m_LastAglTxt != -88888)
            {
                m_LastAglTxt = -88888;
                m_LastVsTxt = -88888;
                m_LastHdgTxt = -88888;
                m_LastGsTxt = -88888;
                m_AltValue.SetText("--");
                m_VsValue.SetText("--");
                m_HdgValue.SetText("---");
                m_GsValue.SetText("--");
                m_GsFill.SetSize(1.0 / DESIGN_W, 2.0 / DESIGN_H);
                m_LastGsPx = -99999;
            }
            return;
        }

        int aglTxt = Math.Round(Math.Max(m_Agl, 0.0));
        int hdgTxt = Math.Round(m_Hdg);
        if (hdgTxt >= 360)
            hdgTxt = 0;
        int gsTxt = Math.Round(Math.Max(m_Gs, 0.0));
        int vsTxt = Math.Round(m_Vs * 10.0);

        if (aglTxt != m_LastAglTxt)
        {
            m_LastAglTxt = aglTxt;
            m_AltValue.SetText(aglTxt.ToString());
        }
        if (hdgTxt != m_LastHdgTxt)
        {
            m_LastHdgTxt = hdgTxt;
            m_HdgValue.SetText(FormatHeading(hdgTxt));
        }
        if (gsTxt != m_LastGsTxt)
        {
            m_LastGsTxt = gsTxt;
            m_GsValue.SetText(gsTxt.ToString());

            int fillPx = Math.Round(Math.Clamp(gsTxt / 200.0, 0.0, 1.0) * 219.0);
            if (fillPx < 1)
                fillPx = 1;
            if (fillPx != m_LastGsPx)
            {
                m_LastGsPx = fillPx;
                m_GsFill.SetSize(fillPx / DESIGN_W, 2.0 / DESIGN_H);
            }
        }
        if (vsTxt != m_LastVsTxt)
        {
            m_LastVsTxt = vsTxt;
            m_VsValue.SetText(FormatTenths(vsTxt));
        }
    }

    protected void ApplyPalette(bool engineOn)
    {
        int mainColor = COL_OFF;
        int secondaryColor = COL_OFF;
        int trackColor = COL_OFF;
        if (engineOn)
        {
            mainColor = COL_WHITE;
            secondaryColor = COL_DIM;
            trackColor = COL_TRACK;
        }

        // Only engine transitions change the three shared widget palettes.
        if (mainColor != m_LastMainColor)
        {
            m_LastMainColor = mainColor;
            SetBucketColor(m_MainWidgets, mainColor);
            SetBucketColor(m_SecondaryWidgets, secondaryColor);
            SetBucketColor(m_TrackWidgets, trackColor);
        }

        // VS is a colour-only warning, without a text caption. Keep it outside
        // the main bucket so an engine transition cannot overwrite a held red cue.
        int vsColor = mainColor;
        if (m_Vs <= WARN_SINK_MPS && m_Agl <= WARN_SINK_AGL_M)
            vsColor = COL_RED;
        if (!engineOn && m_Agl > 3.0)
            vsColor = COL_RED;
        if (vsColor != m_LastVsColor)
        {
            m_LastVsColor = vsColor;
            m_VsValue.SetColor(vsColor);
        }

        // With the engine off, both lit and unlit segments are COL_OFF.
        int fuelOnColor = mainColor;
        int fuelLit = 0;
        if (engineOn)
        {
            if (m_FuelFrac <= WARN_FUEL_FRAC)
                fuelOnColor = COL_AMBER;
            fuelLit = Math.Round(m_FuelFrac * FUEL_SEGMENTS);
            if (fuelLit < 0)
                fuelLit = 0;
            if (fuelLit > FUEL_SEGMENTS)
                fuelLit = FUEL_SEGMENTS;
        }
        if (fuelOnColor == m_LastFuelColor && fuelLit == m_LastFuelLit)
            return;
        if (fuelOnColor != m_LastFuelColor)
        {
            m_LastFuelColor = fuelOnColor;
            m_FuelIcon.SetColor(fuelOnColor);
        }
        m_LastFuelLit = fuelLit;
        int i;
        for (i = 0; i < m_FuelSegs.Count(); i++)
        {
            if (i < fuelLit)
                m_FuelSegs.Get(i).SetColor(fuelOnColor);
            else
                m_FuelSegs.Get(i).SetColor(trackColor);
        }
    }

    protected void SetBucketColor(array<Widget> bucket, int color)
    {
        int i;
        for (i = 0; i < bucket.Count(); i++)
            bucket.Get(i).SetColor(color);
    }

    protected string FormatHeading(int degrees)
    {
        if (degrees < 10)
            return "00" + degrees.ToString();
        if (degrees < 100)
            return "0" + degrees.ToString();
        return degrees.ToString();
    }

    protected string FormatTenths(int tenths)
    {
        string sign = "";
        int value = tenths;
        if (value < 0)
        {
            sign = "-";
            value = -value;
        }

        int whole = value / 10;
        int fraction = value - whole * 10;
        return sign + whole.ToString() + "." + fraction.ToString();
    }
}
