# 06. Verify ES8389 Audio Playback With The Factory GMF Path

This test uses Espressif's `pipeline_play_embed_music` example from `esp-gmf` to verify the onboard ES8389 + NS4150 speaker path.

This time we do not continue with a hand-written I2S bring-up. We use Espressif's `board manager` path. Verified result: after flashing, the onboard speaker plays the embedded audio normally.

Suggested reading order:

1. [bringup.md](bringup.md): clone GMF, select the board, build, flash, and hear audio.
2. [code_walkthrough.md](code_walkthrough.md): after it runs, read how the GMF pipeline, board manager, and ES8389 initialization fit together.

Verified workspace:

```text
gmf-work/06-gmf-es8389-playback/
```

Factory example path:

```text
06-gmf-es8389-playback/esp-gmf/gmf_examples/basic_examples/pipeline_play_embed_music/
```

Source snapshot in this note:

```text
examples/06-gmf-es8389-playback/
```

Note: this `examples/06-gmf-es8389-playback` directory is a lightweight source snapshot for reading. The GMF example depends on components from the full `esp-gmf` repository, so build from the factory example path above.
