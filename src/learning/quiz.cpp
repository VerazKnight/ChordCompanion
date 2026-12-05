#include "learning/quiz.hpp"

#include "theory/pitch.hpp"

#include <algorithm>

int QuizResult::correctCount() const {
    return static_cast<int>(std::count_if(answers.begin(), answers.end(),
                                          [](const QuizAnswer& a) { return a.correct; }));
}

// ------------------------------------------------------------------ generator

QuizGenerator::QuizGenerator(const ChordLogic& chordLogic, const Suggestions& suggestionEngine)
    : logic(chordLogic), suggestions(suggestionEngine) {}

QuizGenerator::Generated QuizGenerator::generate(const QuizSettings& settings,
                                                 std::mt19937& rng) const {
    Generated result;
    result.keyPc = settings.keyPc >= 0 ? Pitch::pitchClass(settings.keyPc)
                                       : std::uniform_int_distribution<int>(0, 11)(rng);

    auto pick = [&rng](const std::vector<Suggestion>& options) {
        std::uniform_int_distribution<std::size_t> choose(0, options.size() - 1);
        return options[choose(rng)].chord();
    };

    const int length = std::max(1, settings.length);
    ChordRef chord = pick(suggestions.starters(result.keyPc));
    for (int i = 0; i < length; ++i) {
        if (i > 0) {
            chord = pick(suggestions.next(result.keyPc, chord));
        }
        int inversion = 0;
        if (settings.includeInversions) {
            const int size = static_cast<int>(logic.chordSize(chord.typeIndex));
            inversion = std::uniform_int_distribution<int>(0, size - 1)(rng);
        }
        result.questions.push_back({chord, inversion});
    }
    return result;
}

// ----------------------------------------------------------------------- quiz

Quiz::Quiz(const ChordLogic& chordLogic, const QuizGenerator& quizGenerator, std::uint32_t seed)
    : logic(chordLogic), generator(quizGenerator), rng(seed) {}

void Quiz::start(const QuizSettings& settings) {
    quizSettings = settings;
    QuizGenerator::Generated generated = generator.generate(settings, rng);
    key = generated.keyPc;
    quizQuestions = std::move(generated.questions);
    quizAnswers.clear();
    index = 0;
    pendingResult.reset();
    startedAt = std::chrono::system_clock::now();
    // Keys held from before the quiz must be released first.
    currentState = State::WaitingForRelease;
}

bool Quiz::running() const {
    return currentState == State::WaitingForRelease || currentState == State::Listening ||
           currentState == State::ShowingAnswer;
}

const QuizQuestion* Quiz::currentQuestion() const {
    if (!running() || index >= quizQuestions.size()) return nullptr;
    return &quizQuestions[index];
}

const QuizAnswer* Quiz::lastAnswer() const {
    return quizAnswers.empty() ? nullptr : &quizAnswers.back();
}

int Quiz::correctCount() const {
    return static_cast<int>(std::count_if(quizAnswers.begin(), quizAnswers.end(),
                                          [](const QuizAnswer& a) { return a.correct; }));
}

QuizAnswer Quiz::grade(const QuizQuestion& question,
                       const std::unordered_set<int>& pressedKeys) const {
    QuizAnswer answer;
    answer.question = question;

    const ChordAnalysis analysis = logic.analyze(pressedKeys);
    answer.playedLabel = analysis.label;

    // Some note sets have more than one reading (C+ = E+ = G#+), so any
    // reading that matches the question counts.
    for (const ChordMatch& match : analysis.matches) {
        if (match.chord() == question.chord && match.inversion == question.inversion) {
            answer.correct = true;
            answer.played = match;
            answer.playedLabel = match.name;
            return answer;
        }
    }
    if (const ChordMatch* best = analysis.best()) {
        answer.played = *best;
    }
    return answer;
}

void Quiz::update(const std::unordered_set<int>& pressedKeys, double now) {
    switch (currentState) {
        case State::WaitingForRelease:
            if (pressedKeys.empty()) {
                currentState = State::Listening;
                questionStart = now;
            }
            break;

        case State::Listening: {
            // Grade once as many different notes are held as the chord has.
            // Fewer notes means the chord is still being built.
            std::unordered_set<int> pcs;
            for (int note : pressedKeys) pcs.insert(Pitch::pitchClass(note));
            const QuizQuestion& question = quizQuestions[index];
            if (pcs.size() >= logic.chordSize(question.chord.typeIndex)) {
                QuizAnswer answer = grade(question, pressedKeys);
                answer.responseSeconds = now - questionStart;
                quizAnswers.push_back(std::move(answer));
                currentState = State::ShowingAnswer;
            }
            break;
        }

        case State::ShowingAnswer:
            if (pressedKeys.empty()) {
                advance();
                if (currentState == State::WaitingForRelease) {
                    currentState = State::Listening;
                    questionStart = now;
                }
            }
            break;

        case State::Idle:
        case State::Finished:
            break;
    }
}

void Quiz::skip() {
    if (currentState != State::WaitingForRelease && currentState != State::Listening) return;

    QuizAnswer answer;
    answer.question = quizQuestions[index];
    answer.skipped = true;
    quizAnswers.push_back(std::move(answer));
    advance();
}

void Quiz::advance() {
    ++index;
    if (index < quizQuestions.size()) {
        currentState = State::WaitingForRelease;
        return;
    }

    currentState = State::Finished;
    QuizResult result;
    result.keyPc = key;
    result.answers = quizAnswers;
    result.startedAt = startedAt;
    result.finishedAt = std::chrono::system_clock::now();
    pendingResult = std::move(result);
}

void Quiz::stop() {
    currentState = State::Idle;
    quizQuestions.clear();
    quizAnswers.clear();
    index = 0;
    pendingResult.reset();
}

std::optional<QuizResult> Quiz::takeResult() {
    std::optional<QuizResult> result = std::move(pendingResult);
    pendingResult.reset();
    return result;
}
