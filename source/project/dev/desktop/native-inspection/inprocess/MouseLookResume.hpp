#pragma once
#include <cstdint>

namespace wuwa_mouse_resume {
// Optional diagnostics only; cursor presence never grants or withdraws permission.
class Presence {
    bool previous_visible_{};
public:
    uint64_t visible_camera_frames{},visible_entries{},strong_guard_cursor_frames{};
    void reset(){previous_visible_=false;}
    void observe(bool character_camera_allowed,bool cursor_visible){
        if(!character_camera_allowed){
            if(cursor_visible)++strong_guard_cursor_frames;
            reset();return;
        }
        if(cursor_visible){++visible_camera_frames;if(!previous_visible_)++visible_entries;}
        previous_visible_=cursor_visible;
    }
};
}
