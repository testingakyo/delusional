#include "events.hpp"

#include "../misc/misc.hpp"
#include "../../features/panorama/scaleform.hpp"
#include "../../features/movement/movement.hpp"
#include "../../features/kill_sound/kill_sound.hpp"
#include "../../features/visuals/visuals.hpp"

hooked_events events;

void hooked_events::fire_game_event(i_game_event* event) {
	auto event_name = event->get_name();

	panorama::scaleform_on_event(event);

	if (!strcmp(event_name, "player_hurt")) {
		features::misc::hitmarker::event(event);
		features::misc::hit_info(event);	}
		if (!strcmp(event_name, "player_death")) {
				features::misc::kill_say(event);
				features::kill_sound::on_player_death(event->get_int("attacker"));
					const int attacker = interfaces::engine->get_player_for_user_id(event->get_int("attacker"));
					if (attacker == interfaces::engine->get_local_player()) {
						const int victim = interfaces::engine->get_player_for_user_id(event->get_int("userid"));
						if (victim > 0)
						features::visuals::player::on_player_death(reinterpret_cast<player_t*>(interfaces::ent_list->get_client_entity(victim)));
					}
			}
	if (!strcmp(event_name, "round_prestart")) {
		recorder->forcestop();
	}

	panorama::scaleform_after_event(event_name);
}
