#ifndef MMODERN_TESTS_SDL_SCRIPTED_TEST_WAIT_H
#define MMODERN_TESTS_SDL_SCRIPTED_TEST_WAIT_H

namespace sdl_test {
inline thread_local bool scriptedWait = false;

// These drivers advance the clock and enqueue input on the loop thread.
// Keep SDL's event pump and the requested deadline calculation in use.
class ScriptedWait {
public:
	explicit ScriptedWait(bool enabled = true) noexcept : previous(scriptedWait) { scriptedWait = enabled; }
	~ScriptedWait() { scriptedWait = previous; }
	ScriptedWait(const ScriptedWait &) = delete;
	ScriptedWait &operator=(const ScriptedWait &) = delete;

private:
	bool previous;
};

inline int scriptedWaitTimeout(int requested) noexcept {
	// SDL handles the event queue sentinel differently for zero and positive
	// timeouts. A positive request still takes the positive path.
	return scriptedWait && requested > 1 ? 1 : requested;
}
}

#endif
