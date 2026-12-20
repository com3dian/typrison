#include "prisonermanager.h"

PrisonerManager::PrisonerManager(QObject *parent)
    : QObject(parent),
      wordGoal(0),
      baseWordCount(0),
      timerProgressLength(0),
      greyWordCount(0),
      tyingWordCount(0),
      isPrisoner(false),
      goalReached(false) {
    }

void PrisonerManager::setWordGoal(int wordGoal, int baseWordCount) {
    this->isPrisoner = true;
    this->wordGoal = wordGoal;
    this->baseWordCount = baseWordCount;
}

void PrisonerManager::handleFullScreenExit() {
    if (!isPrisoner)
        return;

    isPrisoner = false;
    if (goalReached)
        emit exitAfterGoalReached();
    else
        emit prisonerModeFailed(FailureReason::FullScreenExit);
}

void PrisonerManager::clear() {
    this->isPrisoner = false;
    this->goalReached = false;
    wordGoal = 0;
    baseWordCount = 0;
    timerProgressLength = 0;
    greyWordCount = 0;
    tyingWordCount = 0;
    this->updateTypingProgress(0);
}

void PrisonerManager::updateTimerProgress(qreal timerProgressLength) {
    this->timerProgressLength = timerProgressLength;
    greyWordCount = qRound(wordGoal * timerProgressLength) + baseWordCount;
    if (isPrisoner) {
        // if chaser reach the progress, fail the prisoner mode
        if (tyingWordCount <= wordGoal * timerProgressLength + baseWordCount - 0.015) {
            // magic number 0.015 to ensure the chaser moves slightly ahead of the typing progress.
            isPrisoner = false;
            emit prisonerModeFailed(FailureReason::Pace);
            return;
        }
        emit updateTimerProgressInEdit(greyWordCount);
    }
}

/*
update the typing/inputing progress in prisoner mode

*/
void PrisonerManager::updateTypingProgress(int wordCount) {
    this->tyingWordCount = wordCount;
    if (isPrisoner) {
        if (wordCount < baseWordCount) {
            return;
        } else {
            emit updateTypingProgressInProgressBorder(wordCount - baseWordCount);
            if (wordCount - baseWordCount >= wordGoal) {
                this->goalReached = true;
                emit prisonerModeSucceeded();
            }
        }
    }
}

bool PrisonerManager::isGoalReached() {
    return this->goalReached;
}

bool PrisonerManager::isInPrisonerMode() const {
    return this->isPrisoner;
}
