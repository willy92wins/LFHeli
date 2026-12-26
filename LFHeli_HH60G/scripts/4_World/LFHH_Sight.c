// Sight of the copilot of the HH-60G: the ball under the nose.
//
// The core does everything, as on the OH-1 and the MH-6: opening it, panning, zoom, night and thermal
// vision, and leaving. Its eye and its stops are those of the roof sight of the OH-1. Here the eye goes
// under the ball, a little ahead of it on the side it looks to. From there the picture is clear ahead,
// to the right and below. The radar is on its left, and the belly and the wheels are behind.
class LFHH_Sight
{
    static const float UP = 30.0;           // degrees
    static const float DOWN = 90.0;
    static const float ASIDE = 0.014;       // m, axis of the ball in the space of the model
    static const float AHEAD = 4.38;
    static const float HEIGHT = 0.25;       // m, the ball ends at 0.37
    static const float REACH = 0.17;        // m from the axis of the ball

    // Pose of the eye in the space of the model, for degrees to the right and up. The three axes are
    // written out: straight down, a direction and an up vector are the same line and give no picture.
    static void View(float yaw, float pitch, out vector view[4])
    {
        float s = Math.Sin(yaw * Math.DEG2RAD);
        float c = Math.Cos(yaw * Math.DEG2RAD);
        float rise = Math.Sin(pitch * Math.DEG2RAD);
        float level = Math.Cos(pitch * Math.DEG2RAD);
        view[0] = Vector(c, 0, -s);
        view[1] = Vector(-s * rise, level, -c * rise);
        view[2] = Vector(s * level, rise, c * level);
        view[3] = Vector(ASIDE + s * REACH, HEIGHT, AHEAD + c * REACH);
    }
}

#ifndef SERVER
modded class LFHeliFLIRClientSession
{
    // Wide enough for the core never to stop it: UpdatePanInput below sets the real ones.
    override protected void CapturePanLimits()
    {
        super.CapturePanLimits();
        if (!LFHeli_HH60G_Armed.Cast(m_HeliRef))
            return;
        m_PanYawLimitDeg = 3600.0;
        m_PanPitchLimitDeg = LFHH_Sight.DOWN;
    }

    override protected void UpdatePanInput(float timeSlice)
    {
        super.UpdatePanInput(timeSlice);
        if (!LFHeli_HH60G_Armed.Cast(m_HeliRef))
            return;
        while (m_FlirYaw > 180.0)
            m_FlirYaw = m_FlirYaw - 360.0;
        while (m_FlirYaw <= -180.0)
            m_FlirYaw = m_FlirYaw + 360.0;
        m_FlirPitch = Math.Min(m_FlirPitch, LFHH_Sight.UP);
    }

    // The thermal view looks for a clear line from the eye of the core.
    override protected void UpdateCameraTransform()
    {
        super.UpdateCameraTransform();
        if (!LFHeli_HH60G_Armed.Cast(m_HeliRef))
            return;
        vector view[4];
        LFHH_Sight.View(m_FlirYaw, m_FlirPitch, view);
        s_ViewEyeMS = view[3];
        s_ViewAimMS = view[3] + view[2] * LFHELI_FLIR_AIM_LEVER_M;
    }
}

// The core takes the direction and the up vector of the helicopter, which give no picture straight
// down. Here the pose comes whole, from the hull of this very moment.
modded class DayZPlayerCamera1stPersonVehicle
{
    override void OnUpdate(float pDt, out DayZPlayerCameraResult pOutResult)
    {
        super.OnUpdate(pDt, pOutResult);

        int mode;
        int zoom;
        float yaw;
        float pitch;
        if (!LFHeliFLIRClientSession.LFHeliFLIRViewHud(mode, zoom, yaw, pitch))
            return;
        HumanCommandVehicle seated = m_pPlayer.GetCommand_Vehicle();
        if (!seated)
            return;
        LFHeli_HH60G_Armed air = LFHeli_HH60G_Armed.Cast(seated.GetTransport());
        if (!air)
            return;

        vector view[4];
        vector hull[4];
        vector world[4];
        vector seat[4];
        vector camera[4];
        LFHH_Sight.View(yaw, pitch, view);
        air.GetTransform(hull);
        Math3D.MatrixMultiply4(hull, view, world);
        m_pPlayer.GetTransform(seat);
        Math3D.MatrixInvMultiply4(seat, world, camera);
        pOutResult.m_CameraTM[0] = camera[0];
        pOutResult.m_CameraTM[1] = camera[1];
        pOutResult.m_CameraTM[2] = camera[2];
        pOutResult.m_CameraTM[3] = camera[3];
    }
}
#endif
