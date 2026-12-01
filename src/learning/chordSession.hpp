#pragma once

// chordSession.hpp
//
// The "teaching brain" for free play: the chord held right now, the chords
// played so far and the key they suggest, the "what next" ideas, a gentle
// note when a chord is outside the key, and the practice chord picked with
// a "Show" button. The UI only draws this and forwards button presses.
//
// Time is passed in by the caller (seconds, any steady clock), so this class
// can be tested with a fake clock. Nothing in here ever stops the player:
// every answer is a friendly hint.

#include "learning/practice.hpp"
#include "theory/suggestions.hpp"

#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

// Which piano keys glow yellow, and why.
struct Glow {
    std::vector<int> notes;
    std::string caption;
};

class ChordSession {
public:
    static constexpr std::size_t HISTORY_LENGTH = 8;
    static constexpr double PRACTICE_MESSAGE_SECONDS = 10.0;
    static constexpr double NOTICE_SECONDS = 14.0;
    // The key must be based on at least this many chords before a chord
    // counts as "outside the key".
    static constexpr std::size_t NOTICE_MIN_CHORDS = 3;

    enum class Mood { Hint, Happy, Oops };

    // The chord chosen in the Chord helper or with a "Show" button.
    struct Highlight {
        int typeIndex = -1;  // -1 = nothing chosen
        int rootPc = -1;     // -1 = follow the lowest pressed note
        int inversion = 0;

        bool active() const { return typeIndex >= 0; }
    };

    ChordSession(const ChordLogic& logic, const KeyAnalysis& keys, const Suggestions& suggestions);

    // Call once per frame with the keys held on the piano (PianoKeyboard is
    // the source of truth) and the current time in seconds.
    void update(const std::unordered_set<int>& pressedKeys, double now);

    // ---- settings ----
    // Ideas, notes and practice only happen while learning (Learner mode).
    void setLearning(bool learning);
    bool learning() const { return learningOn; }
    void setAutoSuggest(bool on) { autoSuggestOn = on; }
    bool autoSuggest() const { return autoSuggestOn; }
    void setIdleSeconds(double seconds) { idle = seconds; }
    double idleSeconds() const { return idle; }

    // ---- ideas ----
    void requestSuggestions();         // "Show ideas now"
    void hideSuggestions();            // "Hide ideas": wait a full pause again
    void selectSuggestion(int index);  // show one idea on the piano (clears the practice chord)

    // ---- highlight and practice ----
    void setHighlightType(int typeIndex);  // Chord helper dropdown (-1 = none)
    void setHighlightInversion(int inversion);
    void startPractice(ChordRef chord, int inversion);  // a "Show" button
    void clearPractice();
    // True once after the player moved on from the practice chord, so the
    // inversion box can follow what is played again.
    bool takeMovedOn();

    // ---- "outside the key" note ----
    void dismissNotice();
    // "Start fresh here": forget the old chords, work out the key from this one.
    void startFreshHere();

    // Back to a clean teaching state (mode change).
    void reset();

    // ---- state ----
    const ChordAnalysis& analysis() const { return heldAnalysis; }
    const std::optional<ChordMatch>& currentChord() const { return current; }
    const std::vector<ChordRef>& history() const { return played; }
    int keyPc() const { return key; }  // -1 = no key yet
    bool hasPlayed() const { return anythingPlayed; }
    double pausedFor() const { return paused; }

    bool suggestionsVisible() const { return visible; }
    bool suggestedByPause() const { return byPause; }
    const std::vector<Suggestion>& suggestions() const { return ideas; }
    int ideasKeyPc() const { return ideasKey; }  // the key the ideas are in
    int selectedSuggestion() const { return selected; }  // -1 = none clicked
    const std::string& bridgeText() const { return bridge; }
    const std::string& feedback() const { return reply; }

    const Highlight& highlight() const { return chosen; }
    const std::string& practiceMessage() const { return practiceMsg; }
    Mood practiceMood() const { return mood; }

    bool noticeVisible() const { return notice; }
    ChordRef noticeChord() const { return noticeOf; }
    int noticeKeyPc() const { return noticeKey; }

    // Which keys glow. The chosen chord wins; otherwise the selected idea
    // (or the first one). Nothing glows when not learning.
    Glow glow(const std::unordered_set<int>& pressedKeys) const;

private:
    void buildSuggestions();
    void ideasFromChoice(ChordRef chord);
    void checkPractice(const ChordMatch& playedChord, double now);

    const ChordLogic& logic;
    const KeyAnalysis& keys;
    const Suggestions& suggestionEngine;

    bool learningOn = false;
    bool autoSuggestOn = true;
    double idle = 5.0;

    std::unordered_set<int> lastPressed;
    double lastNow = 0.0;
    double lastChangeTime = 0.0;
    double paused = 0.0;
    bool anythingPlayed = false;

    ChordAnalysis heldAnalysis;
    std::optional<ChordMatch> current;
    std::vector<ChordRef> played;
    int key = -1;

    bool visible = false;
    bool requested = false;
    bool byPause = false;
    std::vector<Suggestion> ideas;
    int ideasKey = 0;
    int selected = -1;
    std::string bridge;
    std::string reply;

    Highlight chosen;
    std::string practiceMsg;
    Mood mood = Mood::Hint;
    double practiceTime = 0.0;
    bool movedOn = false;
    ChordRef ideasPick{-1, -1};  // the chosen chord the ideas were last built from

    bool notice = false;
    ChordRef noticeOf;
    int noticeKey = -1;
    double noticeTime = 0.0;
};
