// A scene script as it plays: where everything in it is, which motions its people make and what the camera sees, step
// by step. The rules are those of the original's thorn.dll (docs/original.md).
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "assets/motion.h"
#include "data/scene_script.h"
#include "data/stage.h"

namespace fl {

// A sound that plays now. `event` stays the same as long as it is the same playing.
struct SceneSounding {
    const SceneEvent* event = nullptr;
    const SceneEntity* entity = nullptr;
};

// A joint chain of a person that faces or reaches for a point now.
struct SceneAim {
    std::string bone;       // lower case, the end of the chain
    int above = 0;          // how many joints over it turn along
    Vec3 target;            // in the world
    int front = 2, up = 1;  // axes of the end bone: x, y, z, -x, -y, -z
    bool reach = false;     // goes to the target, else faces it
    bool free = false;      // past the limits of the joints
    float share = 1;
};

// A particle effect as it is now.
struct SceneShine {
    bool on = false;
    float sparam = 0;
};

class SceneRun {
public:
    // Where a hardpoint or a bone of an entity is, in the entity's own space. false if it has none of that name.
    using Finder = std::function<bool(const std::string& entity, const std::string& part, Mat4& out)>;

    // `set`: its places and lights count for what the script does not hold itself. The motions, by lower-case name,
    // must outlive the run; one that is missing is not made.
    SceneRun(SceneScript script, const std::map<std::string, Motion>& motions, const Stage& set = {},
             Finder finder = {});
    ~SceneRun() = default;
    SceneRun(const SceneRun&) = delete;
    SceneRun(SceneRun&&) = delete;
    SceneRun& operator=(const SceneRun&) = delete;
    SceneRun& operator=(SceneRun&&) = delete;

    void step();  // one kTick
    // Where the object of the mission is now that the script hangs on (entities marked "main_object"); what is tied to
    // it goes along at once.
    void anchor(const Mat4& world);
    double time() const;
    bool over() const { return time() >= script_.length; }
    const SceneScript& script() const { return script_; }

    // The camera of the latest cut, nullptr before the first one, and what it sees from where it is now; without a
    // cut the room's own (ambient scripts have none, their noises are heard from there).
    const SceneEntity* camera() const { return script_.camera_at(time()); }
    StageCamera lens() const;
    // A name the scene does not have gives the origin, and no motions.
    Mat4 world(const std::string& name) const;
    const std::vector<Layer>& layers(const std::string& name) const;  // the motions a person makes now
    // What sounds now, whether anybody plays it or not: the scene never waits for its sound.
    const std::vector<SceneSounding>& sounds() const { return sounding_; }
    SceneLevel level(const std::string& name) const;
    // The lights of the set and those the script brings, as they are now.
    const Lighting& lighting() const { return lighting_; }
    // In the order they began: a later one takes over from an earlier one of the same bone.
    std::vector<SceneAim> aims(const std::string& name) const;
    SceneShine shine(const std::string& name) const;

private:
    struct Thing {
        const SceneEntity* entity = nullptr;  // nullptr: a marker of the set
        StageCamera camera;                   // its place, and its lens if it is one
        float floor = 0;
        std::vector<Layer> layers;
        SceneLevel level;
        int lamp = -1;         // of a light: which one in lighting_
        bool carries = false;  // the lamp is the script's own and goes where the entity goes
        float sparam = 0;
        double glows_until = 0;
    };
    struct Reaching {
        const SceneEvent* event = nullptr;
        int who = -1, whom = -1;
        std::string part;  // of `whom`, "" for all of it
        SceneAim aim;      // all but target and share
        double blend = 0;
    };
    struct CurvePoint {
        float at, value, in, out;  // the share of the duration, the value and its slopes
    };
    struct Running {
        const SceneEvent* event = nullptr;
        int who = -1, whom = -1;
        unsigned flags = 0;
        std::string part;  // of `whom`, "" for all of it
        std::vector<CurvePoint> curve;
        double period = 0;
        float before = 0;  // the share of the way it had gone
        Mat4 relative;     // who against whom at the start
        StageCamera lens;  // the camera at the start
        float floor = 0;
        SceneLevel from, to;
        StageLight lit;  // the light at the start
        float sparam_from = 0, sparam_to = 0;
    };
    struct Playing {
        int who = -1;
        const Motion* motion = nullptr;
        double begin = 0, end = 0, from = 0, scale = 1, blend = 0;
        float weight = 1;
        bool loops = false;
        double root = 0;  // where in the motion the root was last taken over
    };

    int index_of(const std::string& name) const;  // -1 for none
    void add_lamp(Thing& thing);
    void change_light(const Running& run, float share);
    void change_lens(const Running& run, float share);
    Mat4 target(const Running& run) const;
    Mat4 part_of(int index, const std::string& name) const;  // of a thing, by hardpoint or bone
    void begin_reach(const SceneEvent& event, int who);
    float share(const Reaching& reaching) const;
    void begin(const SceneEvent& event);
    void begin_sound(const SceneEvent& event, int who);
    void begin_motion(const SceneEvent& event, int who);
    double at(const Playing& playing) const;
    void play_motions();
    void walk(Thing& thing, Playing& playing);
    void apply(Running& run);
    void move(Running& run, float share, float left);
    void attach(const Running& run);
    void follow_path(const Running& run, float share);
    void connect(const Running& run);
    void update();

    SceneScript script_;
    const std::map<std::string, Motion>& motions_;
    Finder finder_;
    std::vector<Thing> things_;
    Lighting lighting_;
    StageCamera set_camera_;
    std::map<std::string, int> index_;  // lower-case name to things_
    std::vector<Running> running_;
    std::vector<Playing> playing_;
    std::vector<SceneSounding> sounding_;
    std::vector<Reaching> reaching_;
    size_t next_ = 0;  // the event that comes next
    long ticks_ = 0;
};

}  // namespace fl
