// ============================================================================
// FLIR sight overlay (client).
//
// Camera framing drawn over the sight in EVERY vision mode: corner brackets, a gapped
// reticle and three readouts (mode, zoom, azimuth/elevation). Lifecycle mirrors
// LFHeliHUD - Init from the mission with the same HUD parent, Show/Tick from OnUpdate,
// Shutdown on mission finish - so the two overlays cannot get out of step.
//
// The tint changes per vision mode: white burns out against a white-hot thermal image,
// so thermal gets amber and NVG gets green.
// ============================================================================

#ifndef SERVER

class LFHeliFLIROverlay
{
    static ref LFHeliFLIROverlay s_Instance;

    // ARGB. Alpha stays well above the engine's low-alpha clamp (~0x30).
    static const int TINT_NORMAL = 0xE6D8F0E0;
    static const int TINT_NVG = 0xE68CFF9E;
    static const int TINT_THERMAL = 0xE6FFC44D;
    // Sentinel for "no value written yet": mode and zoom are non-negative.
    static const int TEXT_UNSET = -1;

    protected Widget m_Root;
    protected TextWidget m_ModeValue;
    protected TextWidget m_ZoomValue;
    protected TextWidget m_AimValue;
    protected ref array<Widget> m_Tinted;

    protected int m_LastTint;
    // Cache the source value, not just the output string, so an unchanged frame does
    // no formatting at all. Aim stays a formatted string: it is not an integer readout.
    protected int m_LastVisionMode;
    protected int m_LastZoomStep;
    protected string m_LastAim;
    protected bool m_Shown;

    static void Init(Widget parent)
    {
        if (s_Instance)
            return;
        s_Instance = new LFHeliFLIROverlay(parent);
    }

    static LFHeliFLIROverlay Get()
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

    void LFHeliFLIROverlay(Widget parent)
    {
        m_Tinted = new array<Widget>();
        m_LastTint = 0;
        m_LastVisionMode = TEXT_UNSET;
        m_LastZoomStep = TEXT_UNSET;
        m_LastAim = "";
        m_Shown = false;

        if (!parent || !GetGame() || !GetGame().GetWorkspace())
        {
            Print("[LFHELI-FLIR-UI] init failed: parent/workspace unavailable");
            return;
        }

        m_Root = GetGame().GetWorkspace().CreateWidgets(
            "LFHeliCore/gui/layouts/LFHeliFLIROverlay.layout", parent);
        if (!m_Root)
        {
            Print("[LFHELI-FLIR-UI] init failed: LFHeliFLIROverlay.layout could not be created");
            return;
        }

        if (!ResolveWidgets())
        {
            Print("[LFHELI-FLIR-UI] init failed: required widget missing");
            ReleaseWidgets();
            return;
        }

        m_Root.Show(false);
    }

    void ~LFHeliFLIROverlay()
    {
        ReleaseWidgets();
    }

    protected void CollectBar(string widgetName)
    {
        Widget bar;

        bar = m_Root.FindAnyWidget(widgetName);
        if (bar)
            m_Tinted.Insert(bar);
    }

    protected bool ResolveWidgets()
    {
        m_ModeValue = TextWidget.Cast(m_Root.FindAnyWidget("ModeValue"));
        m_ZoomValue = TextWidget.Cast(m_Root.FindAnyWidget("ZoomValue"));
        m_AimValue = TextWidget.Cast(m_Root.FindAnyWidget("AimValue"));

        CollectBar("BracketTLH");
        CollectBar("BracketTLV");
        CollectBar("BracketTRH");
        CollectBar("BracketTRV");
        CollectBar("BracketBLH");
        CollectBar("BracketBLV");
        CollectBar("BracketBRH");
        CollectBar("BracketBRV");
        CollectBar("ReticleTL_H");
        CollectBar("ReticleTL_V");
        CollectBar("ReticleTR_H");
        CollectBar("ReticleTR_V");
        CollectBar("ReticleBL_H");
        CollectBar("ReticleBL_V");
        CollectBar("ReticleBR_H");
        CollectBar("ReticleBR_V");
        CollectBar("GuideL");
        CollectBar("GuideR");
        CollectBar("GuideT");
        CollectBar("GuideB");
        CollectBar("PipH");
        CollectBar("PipV");

        if (!m_ModeValue || !m_ZoomValue || !m_AimValue)
            return false;
        if (m_Tinted.Count() != 22)
            return false;
        return true;
    }

    protected void ReleaseWidgets()
    {
        if (m_Root)
            m_Root.Unlink();
        m_Root = null;
        m_ModeValue = null;
        m_ZoomValue = null;
        m_AimValue = null;
        if (m_Tinted)
            m_Tinted.Clear();
        InvalidateTextCache();
    }

    // Forget the last written values so the next shown frame writes all three texts
    // again, even if the numbers did not change while the overlay was hidden.
    protected void InvalidateTextCache()
    {
        m_LastTint = 0;
        m_LastVisionMode = TEXT_UNSET;
        m_LastZoomStep = TEXT_UNSET;
        m_LastAim = "";
    }

    bool IsBuilt()
    {
        return m_Root != null;
    }

    void Show(bool show)
    {
        if (!m_Root)
            return;
        if (show == m_Shown)
            return;
        m_Shown = show;
        m_Root.Show(show);
        if (!show)
            InvalidateTextCache();
    }

    protected int TintForMode(int visionMode)
    {
        if (visionMode == LFHELI_FLIR_VIS_NVG)
            return TINT_NVG;
        if (visionMode == LFHELI_FLIR_VIS_THERMAL)
            return TINT_THERMAL;
        return TINT_NORMAL;
    }

    protected string ModeLabel(int visionMode)
    {
        if (visionMode == LFHELI_FLIR_VIS_NVG)
            return "NVG";
        if (visionMode == LFHELI_FLIR_VIS_THERMAL)
            return "THERMAL";
        return "TV";
    }

    // Signed three-digit readout: "AZ -012" reads at a glance and never changes width.
    protected string AngleText(float degrees)
    {
        int rounded;
        string sign;
        string digits;

        rounded = Math.Round(degrees);
        sign = "+";
        if (rounded < 0)
        {
            sign = "-";
            rounded = -rounded;
        }
        if (rounded > 999)
            rounded = 999;
        digits = rounded.ToString();
        if (rounded < 100)
            digits = "0" + digits;
        if (rounded < 10)
            digits = "0" + digits;
        return sign + digits;
    }

    void Tick(int visionMode, int zoomStep, float yaw, float pitch)
    {
        int tint;
        int i;
        int count;
        string aim;
        Widget bar;

        if (!m_Root)
            return;

        tint = TintForMode(visionMode);
        if (tint != m_LastTint)
        {
            m_LastTint = tint;
            count = m_Tinted.Count();
            for (i = 0; i < count; i = i + 1)
            {
                bar = m_Tinted.Get(i);
                if (bar)
                    bar.SetColor(tint);
            }
            m_ModeValue.SetColor(tint);
            m_ZoomValue.SetColor(tint);
            m_AimValue.SetColor(tint);
        }

        // Compare the source values before formatting: SetText on an unchanged value still
        // relayouts the widget, and building the strings every frame is wasted work.
        if (visionMode != m_LastVisionMode)
        {
            m_LastVisionMode = visionMode;
            m_ModeValue.SetText(ModeLabel(visionMode));
        }

        if (zoomStep != m_LastZoomStep)
        {
            m_LastZoomStep = zoomStep;
            m_ZoomValue.SetText("x" + zoomStep.ToString());
        }

        aim = "AZ " + AngleText(yaw);
        aim = aim + "   EL " + AngleText(pitch);
        if (aim != m_LastAim)
        {
            m_LastAim = aim;
            m_AimValue.SetText(aim);
        }
    }
};

#endif
