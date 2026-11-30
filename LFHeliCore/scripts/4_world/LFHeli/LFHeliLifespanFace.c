#ifndef SERVER

// Client-only. PluginLifespan.SynchBeardVisual bails out for a dead player
// (pluginlifespan.c:238-239) and for a corpse (pluginlifespan.c:293-294), so a
// body painted by the FLIR never gets its own face back once it dies. This
// hook reapplies only the face texture and material of the level the player is
// already at, without those two guards, so the FLIR can restore a corpse too.
// It does not touch the beard or the bloody hands.

modded class PluginLifespan
{
    // Mirror of the face part of SetPlayerLifespanLevel (pluginlifespan.c:302-354).
    // BEARD_EXTRA borrows the BEARD_LARGE face (pluginlifespan.c:345-349) because
    // the extra beard texture belongs on the head, not on the skin.
    void LFHeliRestoreFace(PlayerBase player)
    {
        LifespanLevel level;
        LifespanLevel faceLevel;
        array<ref LifespanLevel> lifespanLevels;

        if (!player)
            return;

        if (!m_PlayerCurrentLevel)
            return;

        if (!m_PlayerCurrentLevel.Contains(player))
            return;

        level = m_PlayerCurrentLevel.Get(player);
        if (!level)
            return;

        faceLevel = level;
        if (level.GetLevel() == LifeSpanState.BEARD_EXTRA)
        {
            if (!m_LifespanLevels)
                return;

            lifespanLevels = m_LifespanLevels.Get(player.GetPlayerClass());
            if (!lifespanLevels)
                return;

            if (lifespanLevels.Count() <= LifeSpanState.BEARD_LARGE)
                return;

            faceLevel = lifespanLevels.Get(LifeSpanState.BEARD_LARGE);
            if (!faceLevel)
                return;
        }

        // SetFaceTexture / SetFaceMaterial: man.c:33,35
        player.SetFaceTexture(faceLevel.GetTextureName());
        player.SetFaceMaterial(faceLevel.GetMaterialName());

        // A decayed corpse repaints its own face in UpdateCorpseStateVisual
        // (playerbase.c:9639), which must win over the restore above.
        if (player.m_CorpseState != 0)
            player.UpdateCorpseStateVisual();
    }
};

#endif
