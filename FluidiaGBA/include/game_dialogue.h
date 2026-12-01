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
        int len = 0;
    };

    inline int wrap_chat(const char* s, ChatLine* out, int max_lines)
    {
        int count = 0;
        int pos = 0;
        while(s[pos] != 0 && count < max_lines)
        {
            while(s[pos] == ' ') { ++pos; }
            if(s[pos] == 0) { break; }

            int nl = pos;
            while(s[nl] != 0 && nl < pos + CHAT_MAX_CHARS && s[nl] != '\n') { ++nl; }

            int end_i = nl;
            if(s[end_i] != 0 && s[end_i] != '\n')
            {
                int cut = end_i;
                while(cut > pos && s[cut] != ' ') { --cut; }
                if(cut > pos) { end_i = cut; }
            }

            int trim_end = end_i;
            while(trim_end > pos && s[trim_end - 1] == ' ') { --trim_end; }

            int n = 0;
            for(int i = pos; i < trim_end && n <= CHAT_MAX_CHARS; ++i)
            {
                out[count].text[n++] = s[i];
            }
            out[count].text[n] = 0;
            out[count].len = n;
            ++count;

            pos = end_i;
            if(s[pos] == '\n') { ++pos; }
        }
        return count;
    }

    inline bool str_eq(const char* a, const char* b)
    {
        if(!a || !b) { return false; }
        int i = 0;
        while(a[i] != 0 && a[i] == b[i]) { ++i; }
        return a[i] == 0 && b[i] == 0;
    }

    inline int resolve_tag(const DialogueNode* nodes, int count, const char* tag)
    {
        if(!nodes || !tag) { return DLG_END; }
        if(str_eq(tag, "@end")) { return DLG_END; }
        for(int i = 0; i < count; ++i)
        {
            if(str_eq(nodes[i].tag, tag)) { return i; }
        }
        return DLG_END;
    }

    inline int resolve_target(const DialogueNode* nodes, int count, int cur, int idx, const char* tag)
    {
        if(tag) { return resolve_tag(nodes, count, tag); }
        if(idx == DLG_NEXT) { return (cur + 1 < count) ? (cur + 1) : DLG_END; }
        return (idx >= 0 && idx < count) ? idx : DLG_END;
    }

    inline const char* node_choice_label(const DialogueNode& node, int idx)
    {
        return node.choices ? node.choices[idx].text : node.inline_choices[idx].label;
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
        bool is_night = false;
        int reveal_chars = 0;
        int total_page_chars = 0;
        int type_tick = 0;
        bn::optional<bn::sprite_ptr> portrait;
        bn::vector<bn::sprite_ptr, 64> text_sprites;
        bn::vector<bn::sprite_ptr, 32> choice_sprites;
        bn::vector<bn::sprite_ptr, 4> box;

        bool active() const { return npc != nullptr || obj != nullptr; }
        bool page_done() const { return reveal_chars >= total_page_chars; }
    };

    inline DialogueScript active_script(const Conversation& c)
    {
        return c.npc ? c.npc->def->nodes : c.obj->nodes;
    }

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
        const DialogueScript scr = active_script(c);
        const DialogueNode& node = scr.nodes[c.node];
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
            label.append(node_choice_label(node, i));
            chat_text.generate((2 * i - (n - 1)) * spacing / 2, 70, label, c.choice_sprites);
        }
    }

    int page_char_count(const Conversation& c)
    {
        const DialogueScript scr = active_script(c);
        const DialogueNode& node = scr.nodes[c.node];
        const bool is_last_page = (c.page + 1 >= c.total_pages);
        const int per_page = (is_last_page && node.choice_count > 0) ? 2 : CHAT_LINES_PER_PAGE;
        const int start_line = c.page * CHAT_LINES_PER_PAGE;

        int total = 0;
        for(int i = 0; i < per_page; ++i)
        {
            const int idx = start_line + i;
            if(idx >= c.line_count) { break; }
            total += c.lines[idx].len;
        }
        return total;
    }

    void draw_chat_page(Conversation& c)
    {
        const char* speaker = c.npc ? c.npc->def->name : c.obj->name;
        const DialogueScript scr = active_script(c);
        const DialogueNode& node = scr.nodes[c.node];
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
        int rem = c.reveal_chars;
        for(int i = 0; i < per_page && rem > 0; ++i)
        {
            const int idx = start_line + i;
            if(idx >= c.line_count) { break; }
            char buf[CHAT_MAX_CHARS + 2];
            int k = 0;
            while(c.lines[idx].text[k] != 0 && k < rem && k <= CHAT_MAX_CHARS)
            {
                buf[k] = c.lines[idx].text[k];
                ++k;
            }
            buf[k] = 0;
            rem -= k;
            if(k > 0)
            {
                chat_text.generate(-112, 49 + i * 10, buf, c.text_sprites);
            }
        }

        if(c.page_done())
        {
            if(!is_last_page || node.choice_count == 0)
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
    }

    void show_node(Conversation& c, bn::sprite_text_generator& text)
    {
        (void)text;
        const DialogueScript scr = active_script(c);
        const DialogueNode* nodes = scr.nodes;
        const int count = scr.count;

        for(int hop = 0; hop < 16; ++hop)
        {
            if(c.node < 0 || c.node >= count) { end_conversation(c); return; }
            const DialogueNode& cur = nodes[c.node];
            if(cur.kind == NODE_RAND)
            {
                if(cur.rand_count > 0 && cur.rand_tags)
                {
                    c.node = resolve_tag(nodes, count, cur.rand_tags[random_int(cur.rand_count)]);
                }
                else if(cur.choice_count > 0)
                {
                    const InlineChoice& ic = cur.inline_choices[random_int(cur.choice_count)];
                    c.node = resolve_target(nodes, count, c.node, ic.next, ic.next_tag);
                }
                else
                {
                    c.node = DLG_END;
                }
            }
            else if(cur.kind == NODE_IF_FOLLOW)
            {
                if(c.npc && c.npc->following) { c.node = resolve_target(nodes, count, c.node, cur.next, cur.next_tag); }
                else                           { c.node = (c.node + 1 < count) ? (c.node + 1) : DLG_END; }
            }
            else if(cur.kind == NODE_IF_NIGHT)
            {
                if(c.is_night) { c.node = resolve_target(nodes, count, c.node, cur.next, cur.next_tag); }
                else           { c.node = (c.node + 1 < count) ? (c.node + 1) : DLG_END; }
            }
            else
            {
                break;
            }
        }

        if(c.node < 0 || c.node >= count) { end_conversation(c); return; }
        const DialogueNode& node = nodes[c.node];

        int resolved_start = node.set_start;
        if(node.set_start_tag) { resolved_start = resolve_tag(nodes, count, node.set_start_tag); }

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
            if(resolved_start >= 0 && resolved_start < count) { npc.start_node = resolved_start; }
        }
        else if(c.obj && c.obj_id >= 0 && c.obj_id < object_count)
        {
            if(resolved_start >= 0 && resolved_start < count) { obj_start_node[c.obj_id] = uint8_t(resolved_start); }
        }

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

        c.total_pages = (c.line_count + CHAT_LINES_PER_PAGE - 1) / CHAT_LINES_PER_PAGE;
        const int rem = c.line_count - (c.total_pages - 1) * CHAT_LINES_PER_PAGE;
        if(node.choice_count > 0 && rem > 2)
        {
            ++c.total_pages;
        }

        c.total_page_chars = page_char_count(c);
        c.reveal_chars = 0;
        c.type_tick = 0;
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

    void start_conversation(Conversation& c, Npc& npc, int player_x, int player_y,
                            bn::sprite_text_generator& text, bool is_night = false)
    {
        c.obj = nullptr;
        c.obj_id = -1;
        c.npc = &npc;
        c.is_night = is_night;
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
        c.is_night = false;
        c.node = (c.obj_id >= 0 && c.obj_id < object_count) ? int(obj_start_node[c.obj_id]) : obj.start_node;
        open_chat_box(c);
        show_node(c, text);
    }

    void update_conversation(Conversation& c, bn::sprite_text_generator& text)
    {
        const DialogueScript scr = active_script(c);
        const DialogueNode& node = scr.nodes[c.node];

        if(!c.page_done())
        {
            if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
            {
                c.reveal_chars = c.total_page_chars;
                draw_chat_page(c);
                return;
            }
            ++c.reveal_chars;
            if(++c.type_tick % 3 == 0) { bn::sound_items::pick.play(bn::fixed(0.25)); }
            draw_chat_page(c);
            return;
        }

        const bool is_last_page = (c.page + 1 >= c.total_pages);
        if(!is_last_page)
        {
            if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
            {
                sfx(1);
                ++c.page;
                c.total_page_chars = page_char_count(c);
                c.reveal_chars = 0;
                c.type_tick = 0;
                draw_chat_page(c);
            }
            return;
        }

        bool advance = false;
        int next = DLG_END;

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
                if(node.choices)
                {
                    next = node.choices[c.choice].next;
                }
                else
                {
                    const InlineChoice& ic = node.inline_choices[c.choice];
                    next = resolve_target(scr.nodes, scr.count, c.node, ic.next, ic.next_tag);
                }
                advance = true;
            }
        }
        else if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
        {
            sfx(1);
            next = resolve_target(scr.nodes, scr.count, c.node, node.next, node.next_tag);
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
