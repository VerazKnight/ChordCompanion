#include "learning/chordSession.hpp"

#include "theory/pitch.hpp"

#include <algorithm>

ChordSession::ChordSession(const ChordLogic& chordLogic, const KeyAnalysis& keyAnalysis,
                           const Suggestions& suggestions)
    : logic(chordLogic), keys(keyAnalysis), suggestionEngine(suggestions) {}

void ChordSession::update(const std::unordered_set<int>& pressedKeys, double now) {
    lastNow = now;

    // Something changed: a key went down or up.
    if (pressedKeys != lastPressed) {
        lastPressed = pressedKeys;
        lastChangeTime = now;
        if (!pressedKeys.empty()) {
            anythingPlayed = true;
        }

        heldAnalysis = logic.analyze(pressedKeys);
        const ChordMatch* identified = heldAnalysis.best();

        // A new full chord goes into the history. Single notes or unfinished
        // chords are fine too, they just do not count as a chord.
        const bool isNewChord = identified != nullptr &&
            (!current || identified->chord() != current->chord());
        if (isNewChord) {
            const int oldKey = key;
            const ChordRef chord = identified->chord();
            reply = visible ? suggestionEngine.feedback(ideas, oldKey, chord) : "";

            // Was this chord outside the key the player has been playing in?
            // Only after a few chords, so the key is not just a guess.
            const bool outside = learningOn && oldKey >= 0 && played.size() >= NOTICE_MIN_CHORDS &&
                                 !keys.isDiatonic(oldKey, chord);

            played.push_back(chord);
            if (played.size() > HISTORY_LENGTH) {
                played.erase(played.begin());
            }

            // The old ideas are done. New ones can appear after the next pause.
            visible = false;
            requested = false;
            selected = -1;

            if (outside) {
                notice = true;
                noticeOf = chord;
                noticeKey = oldKey;
                noticeTime = now;
            } else if (notice && oldKey >= 0 && keys.isDiatonic(oldKey, chord)) {
                notice = false;  // back in the key
            }
        }
        if (identified != nullptr && learningOn) {
            checkPractice(*identified, now);
        }

        current.reset();
        if (identified != nullptr) {
            current = *identified;
        }
        key = keys.detectKey(played);
    }

    paused = now - lastChangeTime;

    if (!practiceMsg.empty() && now - practiceTime > PRACTICE_MESSAGE_SECONDS) {
        practiceMsg.clear();
    }
    if (notice && now - noticeTime > NOTICE_SECONDS) {
        notice = false;  // the note fades by itself
    }

    // The ideas follow the chord chosen with Show or the Chord helper. When
    // that chord changes, the ideas change with it.
    if (learningOn && chosen.active()) {
        int root = chosen.rootPc;
        if (root < 0 && !pressedKeys.empty()) {
            root = Pitch::pitchClass(*std::min_element(pressedKeys.begin(), pressedKeys.end()));
        }
        if (root < 0 && !played.empty()) {
            root = played.back().rootPc;
        }
        const ChordRef pick{root, chosen.typeIndex};
        if (root >= 0 && pick != ideasPick) {
            ideasPick = pick;
            ideasFromChoice(pick);
        }
    } else {
        ideasPick = ChordRef{-1, -1};
    }

    // Learner mode only. Ideas appear after a pause (if turned on) or when
    // asked for. They stay until a new chord is played.
    if (learningOn && !visible) {
        const bool pause = autoSuggestOn && anythingPlayed && paused >= idle;
        if (pause || requested) {
            byPause = pause && !requested;
            buildSuggestions();
        }
    }
}

void ChordSession::buildSuggestions() {
    ideas.clear();
    bridge.clear();
    if (!played.empty() && key >= 0) {
        // Teach from where the player is: in the key, ideas are in that key;
        // outside it, they start fresh from the chord itself.
        const ChordRef& last = played.back();
        ideasKey = suggestionEngine.ideasKeyFor(key, last);
        if (!keys.isDiatonic(key, last)) {
            bridge = suggestionEngine.bridgeMessage(key, last);
        }
        ideas = suggestionEngine.next(ideasKey, last);
    } else {
        ideasKey = 0;
        ideas = suggestionEngine.starters();
    }
    visible = true;
    requested = false;
    selected = -1;
    reply.clear();
}

void ChordSession::ideasFromChoice(ChordRef chord) {
    ideasKey = suggestionEngine.ideasKeyFor(keys.detectKey({chord}), chord);
    bridge.clear();
    ideas = suggestionEngine.next(ideasKey, chord);
    visible = true;
    byPause = false;
    selected = -1;
    reply.clear();
}

void ChordSession::checkPractice(const ChordMatch& playedChord, double now) {
    if (!chosen.active() || chosen.rootPc < 0) {
        return;
    }
    const PracticeOutcome out = judgePractice(logic, {chosen.rootPc, chosen.typeIndex},
                                              chosen.inversion, playedChord);
    practiceMsg = out.message;
    practiceTime = now;
    switch (out.result) {
        case PracticeResult::Correct:
            mood = Mood::Happy;
            chosen = Highlight{};
            break;
        case PracticeResult::WrongInversion:
            mood = Mood::Oops;  // still trying this chord: keep the glow
            break;
        case PracticeResult::DifferentChord:
            mood = Mood::Oops;  // moved on: let the glow go
            chosen = Highlight{};
            movedOn = true;
            break;
    }
}

Glow ChordSession::glow(const std::unordered_set<int>& pressedKeys) const {
    Glow result;
    if (!learningOn) {
        return result;
    }

    int shown = selected;
    if (shown < 0 && visible && !ideas.empty()) {
        shown = 0;  // by default show the first idea
    }

    if (!chosen.active() && visible && shown >= 0 && shown < static_cast<int>(ideas.size())) {
        const ChordRef chord = ideas[static_cast<std::size_t>(shown)].chord();
        result.notes = logic.chordNotes(chord, 0);
        result.caption = "Glowing = " + logic.chordName(chord) + " (an idea, not a rule)";
    } else if (chosen.active()) {
        int root = 0;
        if (chosen.rootPc >= 0) {
            root = chosen.rootPc;
        } else if (!pressedKeys.empty()) {
            root = Pitch::pitchClass(*std::min_element(pressedKeys.begin(), pressedKeys.end()));
        } else if (!played.empty()) {
            root = played.back().rootPc;
        }
        const ChordRef chord{root, chosen.typeIndex};
        result.notes = logic.chordNotes(chord, chosen.inversion);
        result.caption = "Glowing = " + logic.describe(chord, chosen.inversion) + " (your pick)";
    }
    return result;
}

void ChordSession::setLearning(bool learning) {
    if (learning != learningOn) {
        learningOn = learning;
        reset();
    }
}

void ChordSession::requestSuggestions() {
    requested = true;
}

void ChordSession::hideSuggestions() {
    visible = false;
    requested = false;
    selected = -1;
    lastChangeTime = lastNow;  // wait a full pause before showing ideas again
}

void ChordSession::selectSuggestion(int index) {
    if (index >= -1 && index < static_cast<int>(ideas.size())) {
        selected = index;
        clearPractice();  // clicking an idea shows that idea on the piano
    }
}

void ChordSession::setHighlightType(int typeIndex) {
    chosen.typeIndex = typeIndex;
    chosen.rootPc = -1;
    practiceMsg.clear();
}

void ChordSession::setHighlightInversion(int inversion) {
    chosen.inversion = inversion;
}

void ChordSession::startPractice(ChordRef chord, int inversion) {
    chosen = Highlight{chord.typeIndex, chord.rootPc, inversion};
    practiceMsg = "Go ahead and play " + logic.describe(chord, inversion) + ". Take your time!";
    mood = Mood::Hint;
    practiceTime = lastNow;
}

void ChordSession::clearPractice() {
    chosen.typeIndex = -1;
    chosen.rootPc = -1;
    practiceMsg.clear();
}

bool ChordSession::takeMovedOn() {
    const bool result = movedOn;
    movedOn = false;
    return result;
}

void ChordSession::dismissNotice() {
    notice = false;
}

void ChordSession::startFreshHere() {
    played.clear();
    played.push_back(noticeOf);
    key = keys.detectKey(played);
    notice = false;
}

void ChordSession::reset() {
    visible = false;
    requested = false;
    byPause = false;
    selected = -1;
    reply.clear();
    notice = false;
    chosen.typeIndex = -1;
    chosen.rootPc = -1;
    practiceMsg.clear();
    lastChangeTime = lastNow;
}
