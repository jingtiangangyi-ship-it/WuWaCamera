#pragma once
inline constexpr char camera_solver_source[]=R"WUWA_SRC(-- Pure source-v2 camera math. No UObjects, device input, files or XR calls.
local M={modes={original=0,fixed=1,free=2,first=3,left=4,right=5}}
function M.wrap(a) return (a+180)%360-180 end
function M.finite(n) return type(n)=='number' and n==n and math.abs(n)<math.huge end
function M.rotation(r)
    assert(M.finite(r.x) and M.finite(r.y) and M.finite(r.z),'invalid_rotation')
    return {x=math.max(-85,math.min(85,M.wrap(r.x))),y=M.wrap(r.y),z=0}
end
function M.locate(mode,p,pivot,eye,r)
    local rot=M.rotation(r)
    local yaw=math.rad(rot.y); local c,s=math.cos(yaw),math.sin(yaw)
    local pos
    if mode==3 then
        pos={x=eye.x+c*(p.forward-p.distance)-s*p.right,
            y=eye.y+s*(p.forward-p.distance)+c*p.right,z=eye.z+p.up}
    else
        -- Orbit vertically about the shoulder pivot; retain the level-view composition.
        rot.x=math.max(-70,math.min(55,rot.x))
        local pitch=math.rad(rot.x)
        local back=p.distance*math.cos(pitch)
        local side=mode==4 and -1 or mode==5 and 1 or 0
        pos={x=pivot.x-c*back-s*side*(p.lateral or 0),
            y=pivot.y-s*back+c*side*(p.lateral or 0),z=pivot.z+p.height-p.distance*math.sin(pitch)}
    end
    assert(M.finite(pos.x) and M.finite(pos.y) and M.finite(pos.z),'invalid_position')
    return pos,rot
end
function M.command(text,last,t,allowed)
    local seq,mode,at=tostring(text):match('^(%d+):(%d+):([%d%.]+)$')
    seq,mode,at=tonumber(seq),tonumber(mode),tonumber(at)
    if not seq or not mode or not at then return nil,last end
    if seq<=last then return nil,last end
    -- Drain even blocked events; menus/focus return never replay old commands.
    if not allowed or t<at or t-at>.25 or (mode~=0 and mode~=3 and mode~=4 and mode~=5) then return nil,seq end
    return mode,seq
end
return M
)WUWA_SRC";
