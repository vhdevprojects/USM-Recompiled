#pragma once

// Frame rate, resolution, widescreen and draw distance. Settings: usm_modern.ini, section [Render].
extern void modern_render_patch();

// Questions and options run in a loop of their own, one pass draws one picture: keeps them at the picture limit.
extern void modern_render_limit_dialog();
