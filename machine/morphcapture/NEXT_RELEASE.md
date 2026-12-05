# Morph gui2d28 v12 Sweep2

This API 1.40 port passed the host regressions. The maintainer confirmed Sweep2 on OP-XY with the API 1.17 build. A LIVE sweep now retries once if a stored value changes during readback. If it changes again, a fresh AUX or HUD sweep turn resumes movement. A recorded movement value takes over from a HUD turn when it next changes.

During stock song scene changes in the same project, Morph keeps A, B, LIVE and the current sweep. S follows the incoming pattern on each track. Press BYPASS to hear its stored sound.

The instrument HUD follows playback when latched or held. For the shifted HUD, hold the numbered track before Shift. See [the quick reference](QUICK_REFERENCE.md) for gestures and mixed-model project saves.
