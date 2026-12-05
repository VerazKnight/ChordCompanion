#include "learning/practice.hpp"

PracticeOutcome judgePractice(const ChordLogic& logic, ChordRef target, int targetInversion,
                              const ChordMatch& played) {
    PracticeOutcome out;
    const std::string targetName = logic.chordName(target);

    if (played.chord() == target) {
        if (played.inversion == targetInversion) {
            out.result = PracticeResult::Correct;
            out.message = "Yes! " + targetName + ", " + ChordLogic::inversionName(targetInversion) +
                          ". Nailed it! Pick another one to keep going.";
        } else {
            const std::vector<int> want = logic.chordNotes(target, targetInversion);
            out.result = PracticeResult::WrongInversion;
            out.message = "So close! That is " + targetName + ", but in " +
                          ChordLogic::inversionName(played.inversion) + ". For " +
                          ChordLogic::inversionName(targetInversion) + " put " +
                          ChordLogic::noteName(want.front()) + " at the bottom.";
        }
    } else {
        out.result = PracticeResult::DifferentChord;
        out.message = "Oh, you went with " + logic.chordName(played.chord()) + " instead of " +
                      targetName + ". No problem! Press Show again whenever you want to try it.";
    }
    return out;
}
