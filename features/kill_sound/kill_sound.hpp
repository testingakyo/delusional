#pragma once

namespace features::kill_sound {
    void initialize();
    void shutdown();
    void draw();
    void on_player_death(int attacker_user_id);
}
