// Included once from misc.cpp. All coordinates are in display pixels.
namespace poniko_ui {
    static bool second_title = false;

    inline void on_death(int killer_id,int victim_id) {
        auto engine=interfaces::engine;
        if (!engine || killer_id<=0 || victim_id<=0 || killer_id==victim_id) return;
        const int killer=engine->get_player_for_user_id(killer_id);
        if (killer<=0) return;
        int subject=engine->get_local_player();
        if (subject<=0) return;
        if (engine->is_hltv()) {
            auto list=interfaces::ent_list;
            if (!list) return;
            auto camera=list->get<player_t>(subject);
            if (!camera) return;
            auto followed=list->get_client_entity_handle(camera->observer_target());
            if (!followed) return;
            subject=followed->index();
        }
        if (killer==subject) second_title=!second_title;
    }
    struct Row { std::string label; bool local; };
    inline ImU32 row_color(bool local) {
        const float* rgb=local ? c::misc::spectators_list_color_1 : c::misc::spectators_list_color_2;
        auto channel=[](float v){return int(std::clamp(v,0.f,1.f)*255.f+0.5f);};
        return IM_COL32(channel(rgb[0]),channel(rgb[1]),channel(rgb[2]),255);
    }
    inline void paint(float x, float y, int width, const std::vector<Row>& rows) {
        auto d = ImGui::GetForegroundDrawList();
        const auto& style=c::misc::poniko_style;
        const auto alpha=[](int percent){return ((100-std::clamp(percent,0,100))*255+50)/100;};
        const auto tint=[&](const float* rgb,int percent){
            auto cv=[](float v){return int(std::clamp(v,0.f,1.f)*255.f+0.5f);};
            return IM_COL32(cv(rgb[0]),cv(rgb[1]),cv(rgb[2]),alpha(percent));
        };
        const int header_alpha=alpha(style.header_transparency);
        const int rows_alpha=alpha(style.rows_transparency);
        const float right = x + width;
        const float bottom = y + 18 + 16 * rows.size();
        const auto line = [&](float yy, ImU32 col) {
            d->AddRectFilled({x, yy}, {right, yy+1}, col);
        };
        d->AddRectFilled({x,y}, {right,y+18}, IM_COL32(6,5,15,header_alpha));
        const float middle=x+width/2;
        const auto purple=tint(style.stripe[0],style.stripe_transparency);
        const auto center=tint(style.stripe[1],style.stripe_transparency);
        const auto aqua=tint(style.stripe[2],style.stripe_transparency);
        d->AddRectFilledMultiColor({x,y},{middle,y+1},purple,center,center,purple);
        d->AddRectFilledMultiColor({middle,y},{right,y+1},center,aqua,aqua,center);
        line(y+1, IM_COL32(52,47,66,header_alpha*205/255));
        line(y+17, IM_COL32(58,53,73,header_alpha*180/255));
        // Pre-rendered kana. Keep the ninth legacy color slot for V10 configs.
        static constexpr unsigned char glyph[13][81]={
            {0,0,0,103,131,18,28,0,0,40,215,218,255,255,255,133,0,0,0,64,93,100,255,66,5,0,0,76,245,201,219,255,227,254,22,0,41,164,177,165,181,255,100,0,0,0,89,21,0,163,255,93,0,0,45,255,34,0,104,149,58,0,0,14,254,191,78,70,94,6,0,0,0,66,222,255,255,214,18,0,0},
            {0,0,0,4,53,0,0,0,0,9,174,18,55,255,69,0,0,0,40,235,134,255,255,255,177,0,0,42,255,216,50,235,79,255,37,0,50,255,150,104,231,61,255,36,0,32,223,98,255,255,255,184,0,0,0,43,20,255,206,77,1,0,0,0,0,32,158,7,0,0,0,0,0,0,0,0,0,0,0,0,0},
            {0,0,0,3,0,0,38,155,136,68,218,213,255,48,106,213,184,84,55,166,255,186,0,112,255,0,0,0,72,227,3,0,61,255,94,0,0,230,140,0,0,53,255,255,37,23,247,62,0,0,96,211,183,70,32,255,60,0,0,194,165,0,0,0,226,245,75,164,255,56,0,0,0,36,218,255,255,87,0,0,0},
            {0,0,0,0,0,0,12,56,21,0,0,0,0,151,149,139,198,107,98,239,230,233,255,255,255,247,44,46,116,84,54,209,208,48,71,8,0,0,26,173,255,169,0,0,0,0,0,201,184,169,252,0,0,0,0,0,164,233,235,252,0,0,0,0,0,0,162,255,151,0,0,0,0,0,130,255,233,6,0,0,0},
            {0,40,158,0,0,0,0,0,0,150,200,255,229,89,86,129,0,0,140,197,255,156,31,80,255,121,0,0,141,234,0,0,0,138,174,0,188,226,244,29,0,0,0,0,0,255,99,247,42,0,33,146,0,0,159,255,201,0,0,52,255,13,0,0,149,255,94,101,250,248,0,0,0,21,201,255,254,201,53,0,0},
            {31,117,121,64,112,244,237,236,93,118,255,235,228,170,201,29,224,152,125,201,111,207,167,225,87,242,147,114,255,255,213,165,255,171,255,144,131,175,65,206,180,142,0,185,156,118,255,229,249,191,255,229,255,141,118,255,116,109,255,102,26,215,151,27,41,0,144,227,0,0,210,150,0,0,19,250,67,0,204,255,70},
            {0,7,242,252,226,255,190,0,0,0,0,90,59,208,255,72,0,0,0,0,0,119,255,65,0,0,0,0,0,179,255,229,229,218,28,0,1,213,240,79,27,0,219,210,0,0,115,82,208,249,94,109,244,0,0,0,150,226,94,255,255,180,0,0,0,48,231,249,255,196,6,0,0,0,0,5,50,19,0,0,0},
            {0,0,0,0,0,0,0,0,0,147,138,0,0,0,75,41,0,0,206,192,0,0,0,193,221,0,0,189,186,0,0,0,39,255,42,0,175,201,0,0,0,0,236,145,0,131,247,0,129,40,0,192,234,0,74,255,89,255,107,0,134,175,0,0,194,255,213,0,0,0,0,0,0,10,92,17,0,0,0,0,0},
            {0,0,0,29,255,24,0,0,0,0,134,176,188,255,185,176,139,0,0,126,173,185,255,183,172,131,0,15,22,0,47,255,42,2,21,15,133,255,255,255,255,255,255,255,141,0,0,76,255,255,255,68,0,1,0,71,255,183,255,180,255,64,0,141,255,126,25,255,20,132,255,127,68,85,0,33,255,28,0,89,65},
            {1,50,45,87,255,87,44,51,5,41,247,255,253,255,254,255,255,53,0,96,198,28,255,11,177,156,0,0,41,255,85,255,71,247,71,0,134,255,255,249,255,253,255,255,135,21,26,93,255,255,255,95,27,22,0,47,255,178,255,178,255,45,0,125,255,139,22,255,23,141,255,119,80,99,0,30,255,30,0,104,81},
            {0,0,0,0,0,0,0,0,0,0,0,30,235,142,0,0,0,0,0,1,235,255,255,130,0,0,0,0,189,255,0,104,255,84,0,0,119,255,75,0,0,173,255,51,0,34,118,0,0,0,0,240,255,49,0,0,0,0,0,0,27,255,131,0,0,0,0,0,0,0,14,1,0,0,0,0,0,0,0,0,0},
            {0,0,15,138,180,158,52,0,0,0,48,253,255,255,236,255,99,0,0,245,165,34,255,2,114,255,15,87,255,0,119,241,0,0,255,89,122,244,0,219,181,0,0,255,97,92,255,118,255,67,0,115,255,37,0,200,255,152,51,197,255,141,0,0,0,27,0,96,243,91,0,0,0,0,0,0,0,0,0,0,0},
            {50,109,212,219,85,227,206,108,50,78,213,255,255,222,255,255,213,79,0,216,230,255,204,255,223,223,0,0,164,191,206,180,207,186,170,0,63,166,164,153,156,150,162,162,64,153,226,177,255,249,177,163,249,154,41,190,255,238,152,255,171,20,33,0,90,141,255,255,177,10,0,0,0,135,255,189,86,0,0,0,0},
        };
        static constexpr int order[2][8]={{0,1,2,2,2,2,3,4},{5,6,7,8,9,10,11,12}};
        const int* title=order[second_title ? 1 : 0];
        for(int k=0;k<8;++k){
            const int start=((2*k+1)*width)/16-4;
            const auto rgb=style.symbols[k];
            const int opacity=alpha(style.symbols_transparency);
            const auto ch=[](float v){return int(std::clamp(v,0.f,1.f)*255.f+0.5f);};
            const int r=ch(rgb[0]),g=ch(rgb[1]),b=ch(rgb[2]);
            for(int j=0;j<9;++j) for(int i=0;i<9;++i){
                const int a=(glyph[title[k]][9*j+i]*opacity+127)/255;
                if(a>0) d->AddRectFilled({x+start+i,y+5+j},{x+start+i+1,y+6+j},IM_COL32(r,g,b,a));
            }
        }
        const ImU32 left = IM_COL32(43,31,64,rows_alpha), end = IM_COL32(22,22,36,rows_alpha);
        if (rows.empty()) return; // Header already drawn.
        d->PushClipRect({x+2,y+18},{right-2,bottom},true);
        for(int i=0; i<(int)rows.size(); ++i) {
            const float top = y+18+16*i;
            d->AddRectFilledMultiColor({x,top},{x+(width*48/100),top+16},left,end,end,left);
            d->AddRectFilled({x+(width*48/100),top},{right,top+16},end);
            if(i) line(top,IM_COL32(65,58,81,rows_alpha*105/255));
            const float cx=x+8, cy=top+8;
            const ImU32 ink=row_color(rows[i].local);
            d->AddCircleFilled({cx,cy},2.6f,ink,12);
            d->AddCircleFilled({cx,cy},1.2f,IM_COL32(54,39,76,255),10);
            auto font=fonts::iwebz_specs ? fonts::iwebz_specs :
                (fonts::main_spec_font ? fonts::main_spec_font : ImGui::GetFont());
            const char* text=rows[i].label.c_str();
            for(int dy=-1;dy<=1;++dy) for(int dx=-1;dx<=1;++dx)
                if(dx || dy) d->AddText(font,12.f,{x+15+dx,top+2+dy},IM_COL32(0,0,0,225),text);
            d->AddText(font,12.f,{x+15,top+2},ink,text);
        }
        d->PopClipRect();
        line(bottom,IM_COL32(55,51,71,rows_alpha*182/255));
    }

    inline void show() {
        using namespace c::misc;
        std::vector<Row> rows;
        auto list=interfaces::ent_list;
        auto engine=interfaces::engine;
        const int limit=(engine && list && engine->is_in_game())
            ? std::clamp((int)engine->get_max_clients(),0,64) : 0;
        for (int i=1; i<=limit; ++i) {
            auto watcher=list->get<player_t>(i);
            if (!watcher || watcher->dormant() || watcher->is_alive()) continue;
            auto target=list->get_client_entity_handle(watcher->observer_target());
            // Interwebz shows local observers only when targets are hidden.
            if ((!spectatorlist_show_target || spectator_local) && (!target || target!=g::local)) continue;
            if (target && !target->is_alive()) continue;
            player_info_t from{}, to{};
            engine->get_player_info(i,&from);
            from.name[sizeof(from.name)-1]=0;
            if (!from.name[0] || from.ishltv) continue;
            std::string label=from.name;
            if (label=="GOTV") continue;
            if (spectatorlist_show_target && target) {
                engine->get_player_info(target->index(),&to);
                to.name[sizeof(to.name)-1]=0;
                if (to.name[0]) label+=" -> "+std::string(to.name);
            }
            for (auto& ch:label) if ((unsigned char)ch<32) ch=' ';
            rows.push_back({label,target && target==g::local});
        }
        auto& io=ImGui::GetIO();
        const int width=std::clamp(spectatorlist_w,150,500);
        const int height=18+16*(int)rows.size();
        int& x=spectatorlist_x;
        int& y=spectatorlist_y;
        static bool drag=false;
        static ImVec2 grab;
        if (!menu::open || !ImGui::IsMouseDown(0)) drag=false;
        if (menu::open && ImGui::IsMousePosValid() && ImGui::IsMouseClicked(0)
            && ImGui::IsMouseHoveringRect({(float)x,(float)y},{float(x+width),float(y+height)},false)) {
            grab={io.MousePos.x-x,io.MousePos.y-y};
            drag=true;
        }
        // Only the viewport clips the panel. Keep signed offsets when released.
        if (drag && ImGui::IsMousePosValid()) {
            x=static_cast<int>(io.MousePos.x-grab.x);
            y=static_cast<int>(io.MousePos.y-grab.y);
        }
        if (io.DisplaySize.x<=0 || io.DisplaySize.y<=0) return;
        paint((float)x,(float)y,width,rows);
    }
}
