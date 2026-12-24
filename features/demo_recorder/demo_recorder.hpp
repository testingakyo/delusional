#pragma once

namespace features::demo_recorder {
    void initialize();
    void update();
    void on_level_init(const char* map);
    void on_level_shutdown();
    void draw();
}
