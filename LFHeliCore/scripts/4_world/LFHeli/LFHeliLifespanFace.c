#ifndef SERVER

// Client-only. The thermal sight of the FLIR overrides the face of the people it sees and
// the engine has no getter for it, so the own face of each one is worked out here.
// PluginLifespan.SynchBeardVisual cannot give it back to a corpse (pluginlifespan.c:238,
// 293) nor to a class without beard levels, such as every woman (:153-158).

modded class PluginLifespan
{
    override void SynchLifespanVisual(PlayerBase player, int beard_state_visible, bool bloody_hands_visible, bool blood_type_visible, int blood_type)
    {
        super.SynchLifespanVisual(player, beard_state_visible, bloody_hands_visible, blood_type_visible, blood_type);
        LFHeliFLIRThermalPaint.OnLookSynched(player);
    }

    // The face of the beard level the player is at, or the one its class declares.
    bool LFHeliOwnFace(PlayerBase player, out string tex, out string mat)
    {
        array<ref LifespanLevel> levels;
        string path;
        int at;

        // BEARD_EXTRA wears the BEARD_LARGE face (pluginlifespan.c:345-349): that beard
        // belongs on the head, not on the skin.
        at = player.GetLifeSpanState();
        if (at > LifeSpanState.BEARD_LARGE)
            at = LifeSpanState.BEARD_LARGE;

        levels = m_LifespanLevels.Get(player.GetPlayerClass());
        if (levels && at < levels.Count())
        {
            tex = levels.Get(at).GetTextureName();
            mat = levels.Get(at).GetMaterialName();
        }
        else
        {
            path = "CfgFaces " + player.ConfigGetString("faceType") + " Default ";
            GetGame().ConfigGetText(path + "texture", tex);
            GetGame().ConfigGetText(path + "material", mat);
        }

        return tex != "" && mat != "";
    }

    void LFHeliRestoreFace(PlayerBase player)
    {
        string tex;
        string mat;

        if (!LFHeliOwnFace(player, tex, mat))
            return;

        player.SetFaceTexture(tex);
        player.SetFaceMaterial(mat);

        // A decayed corpse repaints its own face in UpdateCorpseStateVisual
        // (playerbase.c:9639), which must win over the restore above.
        if (player.m_CorpseState != 0)
            player.UpdateCorpseStateVisual();
    }
};

#endif
