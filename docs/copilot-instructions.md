# Development Instructions

- Read `docs/ui-guidelines.md` before changing the visual interface of plugins, panels, or custom widgets.
- Write all code, comments, tests, documentation, and user-facing strings in clear **English**.
- Preserve existing interactive behaviour and accessibility when updating UI styling.
- Keep audio-thread paths allocation-free and lock-free (`processBlock`, `Sequencer::process`, `TransportClock::plan`).
- Do not duplicate asset paths, control paint routines, or DSP logic where existing helpers in `MxUi` and `app/` can be reused.
