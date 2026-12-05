# Morph gui2d28

## Sweep2

If a stored parameter changes while Morph checks a LIVE sweep, Morph retries once. If it changes again, turn AUX M1 K4, turn held K4 in the instrument HUD, or turn K4 in the shifted M1 grid to resume. During playback a manual HUD sweep holds until the recorded movement value changes. The [installation guide](INSTALLATION.md) lists the hardware-tested API 1.17 bundle and the API 1.40 port.

## Integration v12 on Open-XY API 1.40

Eren reported a functional pass on OP-XY for the combined machine and SDK. The held M1 HUD seeds an unset A or B from S, and the first ordinary knob turn edits the selected endpoint. The host suite checks this behavior alongside stock menu ownership, song scene changes and project recall. Hardware CPU measurements and independent Windows x86-64 release verification remain pending.


The maintainer reported a full OP-XY hardware pass for `1.4.0-dev-gui2d28` on 28 November 2026. It uses Open-XY API 1.17.

- **Stock song scenes.** With Morph on AUX 4 in the same project, A and B, LIVE, sweep position, movement origin, routing and phrases carry across a stock scene change. S follows the incoming patterns. BYPASS returns routed tracks to their own stored sounds, including patterns shared between scenes.
- **Instrument HUD.** A latched HUD follows playback. A held HUD stays open while the numbered track is down. Hold the track first and then Shift to keep the shifted controls available. Release the track to close a momentary HUD.
- **Different synths or filters.** Compatible controls keep following the sweep. Each incoming model retains its model-specific settings where the captures differ. Stock parameter locks keep playing.
- **Project saves.** A project opens in BYPASS. Use gui2d28 or later for companions that contain captures from different models. Portable A/B slots require matching endpoint models for each selected track.

[Illustrated quick reference](Morph-Quick-Reference.pdf) · [Performance grids](PERFORMANCE-GRID.md) · [Validation](VALIDATION.md)
