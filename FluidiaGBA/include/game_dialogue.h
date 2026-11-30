#ifndef GAME_DIALOGUE_H
#define GAME_DIALOGUE_H

namespace
{
    constexpr int CHAT_MAX_CHARS = 34;   // chars per line in 8x8 variable font (~204px)
    constexpr int CHAT_MAX_LINES = 12;
    constexpr int CHAT_LINES_PER_PAGE = 3;

    struct ChatLine
    {
        char text[CHAT_MAX_CHARS + 2] = {};
    };

    inline int wrap_chat(const char* s, ChatLine* out, int max_lines)
    {
        int len = 0;
        while(s[len] != 0) { ++len; }

        int count = 0;
        int pos = 0;
        while(pos < len && count < max_lines)
        {
            while(pos < len && s[pos] == ' ') { ++pos; }
            if(pos >= len) { break; }

            int nl = pos;
            while(nl < len && nl < pos + CHAT_MAX_CHARS && s[nl] != '\n') { ++nl; }

            int end = nl;
            if(end < len && s[end] != '\n')
            {
                int cut = end;
                while(cut > pos && s[cut] != ' ') { --cut; }
                if(cut > pos) { end = cut; }
            }

            int trim_end = end;
            while(trim_end > pos && s[trim_end - 1] == ' ') { --trim_end; }

            int n = 0;
            for(int i = pos; i < trim_end && n <= CHAT_MAX_CHARS; ++i)
            {
                out[count].text[n++] = s[i];
            }
            out[count].text[n] = 0;
            ++count;

            pos = end;
            if(pos < len && s[pos] == '\n') { ++pos; }
        }
        return count;
    }

    struct Conversation
    {
        Npc* npc = nullptr;
        const MapObjectDef* obj = nullptr;
        int obj_id = -1;
        int node = 0;
        int page = 0;
        int total_pages = 1;
        int line_count = 0;
        ChatLine lines[CHAT_MAX_LINES];
        int choice = 0;
        int battle_npc = -1;
        bn::optional<bn::sprite_ptr> portrait;
        bn::vector<bn::sprite_ptr, 64> text_sprites;
        bn::vector<bn::sprite_ptr, 32> choice_sprites;
        bn::vector<bn::sprite_ptr, 4> box;

        bool active() const { return npc != nullptr || obj != nullptr; }
    };

    void end_conversation(Conversation& c)
    {
        c.npc = nullptr;
        c.obj = nullptr;
        c.obj_id = -1;
        c.portrait.reset();
        c.text_sprites.clear();
        c.choice_sprites.clear();
        c.box.clear();
    }

    void draw_choices(Conversation& c)
    {
        const DialogueNode* nodes = c.npc ? c.npc->def->nodes : c.obj->nodes;
        const DialogueNode& node = nodes[c.node];
        const int n = node.choice_count;
        const int spacing = n <= 2 ? 104 : 74;

        bn::sprite_text_generator chat_text(common::variable_8x8_sprite_font);
        chat_text.set_bg_priority(0);
        chat_text.set_z_order(-12);
        chat_text.set_center_alignment();

        c.choice_sprites.clear();
        for(int i = 0; i < n; ++i)
        {
            bn::string<24> label(i == c.choice ? "> " : "  ");
            label.append(node.choices[i].text);
            chat_text.generate((2 * i - (n - 1)) * spacing / 2, 70, label, c.choice_sprites);
        }
    }

    void draw_chat_page(Conversation& c)
    {
        const char* speaker = c.npc ? c.npc->def->name : c.obj->name;
        const DialogueNode* nodes = c.npc ? c.npc->def->nodes : c.obj->nodes;
        const DialogueNode& node = nodes[c.node];
        const bool is_last_page = (c.page + 1 >= c.total_pages);
        const int per_page = (is_last_page && node.choice_count > 0) ? 2 : CHAT_LINES_PER_PAGE;

        bn::sprite_text_generator chat_text(common::variable_8x8_sprite_font);
        chat_text.set_bg_priority(0);
        chat_text.set_z_order(-12);
        chat_text.set_left_alignment();

        c.text_sprites.clear();
        c.choice_sprites.clear();

        if(speaker && speaker[0] != 0)
        {
            chat_text.generate(-112, 39, speaker, c.text_sprites);
        }

        const int start_line = c.page * CHAT_LINES_PER_PAGE;
        for(int i = 0; i < per_page; ++i)
        {
            const int idx = start_line + i;
            if(idx >= c.line_count) { break; }
            chat_text.generate(-112, 49 + i * 10, c.lines[idx].text, c.text_sprites);
        }

        if(!is_last_page || (node.choice_count == 0 && node.next != DLG_END))
        {
            chat_text.set_right_alignment();
            chat_text.generate(114, 72, "v", c.text_sprites);
        }

        if(is_last_page && node.choice_count > 0)
        {
            c.choice = 0;
            draw_choices(c);
        }
    }

    void show_node(Conversation& c, bn::sprite_text_generator& text)
    {
        (void)text;
        const DialogueNode* nodes = c.npc ? c.npc->def->nodes : c.obj->nodes;
        const DialogueNode& node = nodes[c.node];

        if(c.npc)
        {
            Npc& npc = *c.npc;
            if(node.action == ACT_FOLLOW)
            {
                npc.following = true;
            }
            else if(node.action == ACT_STOP_FOLLOW)
            {
                npc.following = false;
                npc.running = false;
                npc.home_x = npc.x.integer();
                npc.home_y = npc.y.integer();
                npc.state = NPC_WAIT;
                npc.timer = 60;
            }
            if(node.action == ACT_BATTLE && npc.def->fight)
            {
                c.battle_npc = npc.id;
            }
            if(node.set_start >= 0) { npc.start_node = node.set_start; }
        }
        else if(c.obj && c.obj_id >= 0 && c.obj_id < object_count)
        {
            if(node.set_start >= 0) { obj_start_node[c.obj_id] = uint8_t(node.set_start); }
        }

        // Update 64x64 Portrait sitting on top of the left side of the chat box
        const bn::sprite_item* p_item = c.npc ? c.npc->def->portrait : nullptr;
        if(p_item)
        {
            const int emo = (node.emotion >= 0 && node.emotion < p_item->tiles_item().graphics_count())
                            ? node.emotion : 0;
            if(!c.portrait)
            {
                c.portrait = p_item->create_sprite(-84, 0, emo);
                c.portrait->set_bg_priority(0);
                c.portrait->set_z_order(-11);
            }
            else
            {
                c.portrait->set_tiles(p_item->tiles_item(), emo);
            }
        }
        else
        {
            c.portrait.reset();
        }

        c.line_count = wrap_chat(node.text, c.lines, CHAT_MAX_LINES);
        if(c.line_count < 1)
        {
            c.lines[0].text[0] = 0;
            c.line_count = 1;
        }
        c.page = 0;

        // If the final page has choices and >2 lines on it, spill onto one more page so choices never overlap text
        c.total_pages = (c.line_count + CHAT_LINES_PER_PAGE - 1) / CHAT_LINES_PER_PAGE;
        const int rem = c.line_count - (c.total_pages - 1) * CHAT_LINES_PER_PAGE;
        if(node.choice_count > 0 && rem > 2)
        {
            ++c.total_pages;
        }

        draw_chat_page(c);
    }

    void open_chat_box(Conversation& c)
    {
        c.box.clear();
        for(int i = 0; i < 4; ++i)
        {
            bn::sprite_ptr b = bn::sprite_items::black_block.create_sprite(bn::fixed(-96 + i * 64), 64);
            b.set_bg_priority(0);
            b.set_z_order(-10);
            c.box.push_back(b);
        }
    }

    void start_conversation(Conversation& c, Npc& npc, int player_x, int player_y, bn::sprite_text_generator& text)
    {
        c.obj = nullptr;
        c.obj_id = -1;
        c.npc = &npc;
        c.node = npc.start_node;
        face_player(npc, player_x, player_y);
        open_chat_box(c);
        show_node(c, text);
    }

    void start_object_conversation(Conversation& c, const MapObjectDef& obj, bn::sprite_text_generator& text)
    {
        c.npc = nullptr;
        c.obj = &obj;
        c.obj_id = &obj - object_defs;
        c.node = (c.obj_id >= 0 && c.obj_id < object_count) ? int(obj_start_node[c.obj_id]) : obj.start_node;
        open_chat_box(c);
        show_node(c, text);
    }

    void update_conversation(Conversation& c, bn::sprite_text_generator& text)
    {
        const DialogueNode* nodes = c.npc ? c.npc->def->nodes : c.obj->nodes;
        const DialogueNode& node = nodes[c.node];
        const bool is_last_page = (c.page + 1 >= c.total_pages);

        if(!is_last_page)
        {
            if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
            {
                sfx(1);
                ++c.page;
                draw_chat_page(c);
            }
            return;
        }

        bool advance = false;
        int next = node.next;

        if(node.choice_count > 0)
        {
            if(bn::keypad::left_pressed() && c.choice > 0)
            {
                sfx(2);
                --c.choice;
                draw_choices(c);
            }
            else if(bn::keypad::right_pressed() && c.choice < node.choice_count - 1)
            {
                sfx(2);
                ++c.choice;
                draw_choices(c);
            }

            if(bn::keypad::a_pressed())
            {
                sfx(1);
                next = node.choices[c.choice].next;
                advance = true;
            }
        }
        else if(bn::keypad::a_pressed())
        {
            sfx(1);
            advance = true;
        }

        if(advance)
        {
            if(next == DLG_END)
            {
                end_conversation(c);
            }
            else
            {
                c.node = next;
                show_node(c, text);
            }
        }
    }
}

#endif
