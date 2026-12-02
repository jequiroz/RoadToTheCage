#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Preliminary fight values can be adjusted after playtesting.
enum {
    OPPONENT_STARTING_HEALTH = 100,
    ATTACK_DAMAGE = 30,
    COUNTER_DAMAGE = 15,
    OPPONENT_DAMAGE = 40,
    RECOVERY_AMOUNT = 20,
    MAX_ROUNDS = 3,
    CONTRACT_MIN_HEALTH = 40,
    MAX_SKILL = 100,
    TRAINING_INCREASE = 5
};

enum FightOutcome { FIGHT_WIN, FIGHT_LOSS, FIGHT_DRAW };
enum FightMethod { FIGHT_FINISH, FIGHT_DECISION };

struct FightResult {
    enum FightOutcome outcome;
    enum FightMethod method;
    int roundsCompleted;
    int opponentHealth;
};

struct SkillTier {
    int maximumSkill;
    int staminaCost;
    int successRate;
};

static const struct SkillTier skillTiers[] = {
    {40, 30, 40}, {60, 25, 60}, {80, 20, 80},
    {90, 10, 90}, {100, 10, 100}
};

// Stores the fighter's information.
struct Fighter {
    int health;
    int maxHealth;
    int stamina;
    int maxStamina;
    int strikingPower;
    int wrestlingPower;
    int bjjPower;
    int trainingsCompleted;
    int fightingStyle;
    int difficulty;
};

enum CareerStatus { NO_GAME, GAME_IN_PROGRESS, GAME_COMPLETED };

struct Career {
    enum CareerStatus status;
    struct Fighter fighter;
    struct FightResult fight;
    int contractEarned;
};

// Each question stores its text, four possible answers, and the correct number.
struct Question {
    const char *discipline;
    const char *prompt;
    const char *answers[4];
    int correctAnswer;
};

static const struct Question trainingQuestions[] = {
    {"Striking", "Which punch is usually thrown with the lead hand?",
     {"Jab", "Cross", "Rear uppercut", "Rear hook"}, 1},
    {"Wrestling", "What is a double-leg takedown primarily used to do?",
     {"Escape a submission", "Bring an opponent to the ground",
      "Block a punch", "Score a knockout"}, 2},
    {"Brazilian Jiu-Jitsu", "Which technique is a Brazilian Jiu-Jitsu submission?",
     {"Jab", "Sprawl", "Armbar", "Leg kick"}, 3}
};

/* Desktop input/output. These functions are the boundary between the game
   and the terminal. The STM32 project can provide its own I/O later. */
static void gameWrite(const char *text)
{
    fputs(text, stdout);
    fflush(stdout);
}

static void gameWriteNumber(int value)
{
    printf("%d", value);
}

static void displayMainMenuArt(void)
{
    gameWrite("\n"
              "█████▄   ▄▄▄   ▄▄▄  ▄▄▄▄    ██████ ▄▄▄    ██████ ▄▄ ▄▄ ▄▄▄▄▄   ▄█████  ▄▄▄   ▄▄▄▄ ▄▄▄▄▄\n"
              "██▄▄██▄ ██▀██ ██▀██ ██▀██     ██  ██▀██     ██   ██▄██ ██▄▄    ██     ██▀██ ██ ▄▄ ██▄▄\n"
              "██   ██ ▀███▀ ██▀██ ████▀     ██  ▀███▀     ██   ██ ██ ██▄▄▄   ▀█████ ██▀██ ▀███▀ ██▄▄▄\n"
              "=======================================================================================\n"
              "                            TRAIN. FIGHT. EARN YOUR CONTRACT.\n"
              "\n"
              "                             _____________________________\n"
              "                            /                             \\\n"
              "                           /   O                     O     \\\n"
              "                          |   /|\\__               __/|\\     |\n"
              "                          |   / \\                   / \\     |\n"
              "                          |---------------------------------|\n"
              "                           \\                               /\n"
              "                            \\_____________________________/\n"
              "\n"
              "                                  1. New Game\n"
              "                                  2. Continue Game\n"
              "                                  3. Quit Game\n"
              "\n");
}

// Each row is kept separately so the artwork can be reused in other screens.
static const char *const fightingStyleArt[3][11] = {
    {
        "       _______",
        "     /         \\",
        "    /           \\",
        "   |             |",
        "   |       ____  |",
        "   |      /    \\ /",
        "    \\____/_____/",
        "      |=======|",
        "      |_______|",
        "",
        ""
    },
    {
        "       _______",
        "     /=========\\",
        "    /           \\",
        "   (O)         (O)",
        "   (O)         (O)",
        "    \\           /",
        "     \\         /",
        "      \\_______/",
        "        |___|",
        "",
        ""
    },
    {
        "       __   __",
        "   ___/  \\ /  \\___",
        "  /   |   V   |   \\",
        " /    |  /    |    \\",
        "/____/| /     |\\____\\",
        "      |/      |",
        "      |=======|",
        "      |==+====|",
        "      | / \\   |",
        "      |/   \\  |",
        "      |_______|"
    }
};

static void displayFightingStyleArtRow(int style, int row)
{
    gameWrite(fightingStyleArt[style][row]);
}

static void displayFightingStyleMenu(void)
{
    enum { COLUMN_WIDTH = 32, ART_ROWS = 11 };
    static const char padding[] = "                                ";
    gameWrite("\n========================== CHOOSE YOUR FIGHTING STYLE ==========================\n\n");

    for (int row = 0; row < ART_ROWS; row++) {
        for (int style = 0; style < 3; style++) {
            displayFightingStyleArtRow(style, row);
            if (style < 2) {
                size_t length = strlen(fightingStyleArt[style][row]);
                if (length < COLUMN_WIDTH) {
                    gameWrite(padding + length);
                }
            }
        }
        gameWrite("\n");
    }

    gameWrite("\n"
              "1. STRIKER                      2. WRESTLER                     3. BRAZILIAN JIU-JITSU\n"
              "Master of punches, kicks, and   Control the fight through       Specialize in ground combat,\n"
              "stand-up combat.                takedowns and physical          submissions, and technique.\n"
              "                                dominance.\n"
              "Specialty: Striking Power       Specialty: Wrestling Power      Specialty: BJJ Power\n\n");
}

// Return a menu choice, or 0 when input ends.
static int gameReadChoice(int maxChoice)
{
    for (;;) {
        int choice = 0;
        int valid = 1;
        int ch;

        gameWrite("Enter your choice: ");
        while ((ch = getchar()) != '\n' && ch != EOF) {
            if (isspace(ch)) {
                continue;
            }
            if (choice == 0 && ch >= '1' && ch <= '0' + maxChoice) {
                choice = ch - '0';
            } else {
                valid = 0;
            }
        }

        if (valid && choice != 0 && !ferror(stdin)) {
            return choice;
        }
        if (ch == EOF) {
            return 0;
        }
        gameWrite("Invalid choice, retry again\n");
    }
}

// Game rules do not read from or write to the terminal.
static struct Fighter createFighter(int fightingStyle, int difficulty)
{
    struct Fighter player = {100, 100, 100, 100, 30, 30, 30, 0,
                             fightingStyle, difficulty};

    switch (fightingStyle) {
        case 1: player.strikingPower = 50; break;
        case 2: player.wrestlingPower = 50; break;
        case 3: player.bjjPower = 50; break;
    }

    switch (difficulty) {
        case 1:
            player.health = player.maxHealth = 120;
            player.stamina = player.maxStamina = 110;
            break;
        case 2:
            player.health = player.maxHealth = 100;
            player.stamina = player.maxStamina = 100;
            break;
        case 3:
            player.health = player.maxHealth = 80;
            player.stamina = player.maxStamina = 90;
            break;
    }
    return player;
}

static void trainFighter(struct Fighter *player, int trainingArea)
{
    int *skill;
    switch (trainingArea) {
        case 1: skill = &player->strikingPower; break;
        case 2: skill = &player->wrestlingPower; break;
        case 3: skill = &player->bjjPower; break;
        default: return;
    }
    if (*skill >= MAX_SKILL) {
        return;
    }
    if (*skill > MAX_SKILL - TRAINING_INCREASE) {
        *skill = MAX_SKILL;
    } else {
        *skill += TRAINING_INCREASE;
    }
    player->trainingsCompleted++;
}

static int isCorrectAnswer(const struct Question *question, int answer)
{
    return answer == question->correctAnswer;
}

static void displayQuestion(const struct Question *question)
{
    gameWrite(question->prompt);
    gameWrite("\n");
    for (int i = 0; i < 4; i++) {
        gameWriteNumber(i + 1);
        gameWrite(". ");
        gameWrite(question->answers[i]);
        gameWrite("\n");
    }
}

// Keep asking the selected question until it is answered or input ends.
static int askQuestion(const struct Question *question)
{
    gameWrite("\n--- ");
    gameWrite(question->discipline);
    gameWrite(" Training Challenge ---\n");
    displayQuestion(question);

    for (;;) {
        int answer = gameReadChoice(4);
        if (answer == 0) {
            return 0;
        }
        if (isCorrectAnswer(question, answer)) {
            gameWrite("Correct! Training completed.\n");
            return 1;
        }
        gameWrite("Incorrect answer. Try again.\n");
    }
}

static void showStats(const struct Fighter *player)
{
    gameWrite("\n--- FIGHTER STATS ---\nHealth: ");
    gameWriteNumber(player->health);
    gameWrite("/");
    gameWriteNumber(player->maxHealth);
    gameWrite("\nStamina: ");
    gameWriteNumber(player->stamina);
    gameWrite("/");
    gameWriteNumber(player->maxStamina);
    gameWrite("\nStriking Power: ");
    gameWriteNumber(player->strikingPower);
    gameWrite("\nWrestling Power: ");
    gameWriteNumber(player->wrestlingPower);
    gameWrite("\nBJJ Power: ");
    gameWriteNumber(player->bjjPower);
    gameWrite("\nTrainings Completed: ");
    gameWriteNumber(player->trainingsCompleted);
    gameWrite("\n");
}

enum PlayerLocation {
    LOCATION_LOBBY,
    LOCATION_TRAINING_HALL,
    LOCATION_STRIKING,
    LOCATION_WRESTLING,
    LOCATION_BJJ
};

static void displayLobbyMap(enum PlayerLocation location)
{
    gameWrite("\n"
        "+-------------------------------------------------------------------+\n"
        "|                            MAIN LOBBY                             |\n"
        "+----------------------+---------------------+----------------------+\n"
        "|                      |                     |                      |\n"
        "| [1] TRAINING CENTER  |  [2] FIGHTER STATS  |   [3] CAGE FIGHT     |\n"
        "|                      |                     |                      |\n"
        "|    _          _      |    ___________      |      _________       |\n"
        "|   |_|========|_|     |   | STR: ---- |     |     /         \\      |\n"
        "|   |_|        |_|     |   | WRS: ---- |     |    /           \\     |\n"
        "|                      |   | BJJ: ---- |     |   |             |    |\n"
        "|                      |   |___________|     |    \\           /     |\n"
        "|                      |                     |     \\_________/      |\n"
        "|                      |                     |                      |\n"
        "+--------+    +--------+--------+   +--------+--------+    +--------+\n"
        "|                                                                   |\n"
        "|                                                                   |\n"
        "|                                 ");
    gameWrite(location == LOCATION_LOBBY ? "@" : " ");
    gameWrite("                                 |\n"
        "|                                                                   |\n"
        "|                                                                   |\n"
        "+-------------------------------------------------------------------+\n\n"
        "1. Go to Training Center\n"
        "2. View Fighter Stats\n"
        "3. Go to Cage Fight\n"
        "4. Return to Main Menu\n");
}

static void displayTrainingMap(enum PlayerLocation location)
{
    gameWrite("\n"
        "+-----------------------------------------------------------------+\n"
        "|                         TRAINING CENTER                         |\n"
        "+---------------------+---------------------+---------------------+\n"
        "|                     |                     |                     |\n"
        "|    [1] STRIKING     |    [2] WRESTLING    |   [3] JIU-JITSU     |\n"
        "|                     |                     |                     |\n"
        "|       _____         |     +---------+     |       __   __       |\n"
        "|      |     |        |     |         |     |   ___/  \\ /  \\___   |\n"
        "|      | BAG |        |     |   MAT   |     |  /   |   V   |   \\  |\n"
        "|      |     |        |     |         |     |  \\___|       |___/  |\n"
        "|      |_____|        |     +---------+     |      |=======|      |\n"
        "|          ");
    gameWrite(location == LOCATION_STRIKING ? "@" : " ");
    gameWrite("          |          ");
    gameWrite(location == LOCATION_WRESTLING ? "@" : " ");
    gameWrite("          |          ");
    gameWrite(location == LOCATION_BJJ ? "@" : " ");
    gameWrite("          |\n"
        "|        G            |          H          |          B          |\n"
        "+--------+   +--------+--------+   +--------+--------+   +--------+\n"
        "|                                                                 |\n"
        "|                         TRAINING HALL                           |\n"
        "|                                                                 |\n"
        "|                              ");
    gameWrite(location == LOCATION_TRAINING_HALL ? "@" : " ");
    gameWrite("                                  |\n"
        "|                                                                 |\n"
        "+------------------------+           +----------------------------+\n"
        "                         |   EXIT    |\n"
        "                         +-----------+\n");
}

static void trainingCenter(struct Fighter *player)
{
    enum PlayerLocation location = LOCATION_TRAINING_HALL;
    for (;;) {
        displayTrainingMap(location);
        gameWrite("\n1. Train Striking");
        gameWrite(player->strikingPower >= MAX_SKILL ? " [MAXED OUT]\n" : "\n");
        gameWrite("2. Train Wrestling");
        gameWrite(player->wrestlingPower >= MAX_SKILL ? " [MAXED OUT]\n" : "\n");
        gameWrite("3. Train BJJ");
        gameWrite(player->bjjPower >= MAX_SKILL ? " [MAXED OUT]\n" : "\n");
        gameWrite("4. Exit Training Center to Lobby\n");
        int choice = gameReadChoice(4);
        if (choice == 0 || choice == 4) {
            return;
        }

        const int skills[] = {player->strikingPower, player->wrestlingPower,
                              player->bjjPower};
        if (skills[choice - 1] >= MAX_SKILL) {
            gameWrite("This skill has already reached its maximum level.\n");
            continue;
        }

        location = (enum PlayerLocation)(LOCATION_STRIKING + choice - 1);
        displayTrainingMap(location);
        if (!askQuestion(&trainingQuestions[choice - 1])) {
            return;
        }
        trainFighter(player, choice);
        location = LOCATION_TRAINING_HALL;
        if (choice == 1) {
            gameWrite("Striking Power increased! Current Striking Power: ");
            gameWriteNumber(player->strikingPower);
        } else if (choice == 2) {
            gameWrite("Wrestling Power increased! Current Wrestling Power: ");
            gameWriteNumber(player->wrestlingPower);
        } else {
            gameWrite("BJJ Power increased! Current BJJ Power: ");
            gameWriteNumber(player->bjjPower);
        }
        gameWrite("\n");
    }
}

static int staminaCost(int skill)
{
    for (unsigned int i = 0; i < sizeof skillTiers / sizeof skillTiers[0]; i++) {
        if (skill <= skillTiers[i].maximumSkill) {
            return skillTiers[i].staminaCost;
        }
    }
    return skillTiers[4].staminaCost;
}

static int attackSuccessRate(int skill)
{
    for (unsigned int i = 0; i < sizeof skillTiers / sizeof skillTiers[0]; i++) {
        if (skill <= skillTiers[i].maximumSkill) {
            return skillTiers[i].successRate;
        }
    }
    return skillTiers[4].successRate;
}

static int dealDamage(int *health, int damage)
{
    if (damage > *health) {
        damage = *health;
    }
    *health -= damage;
    return damage;
}

static void displayCageFightArt(void)
{
    gameWrite("       ________________\n"
              "      /                \\\n"
              "     /                  \\\n"
              "    |    O        O      |\n"
              "    |   /|\\_    _/|\\     |\n"
              "    |   / \\      / \\     |\n"
              "    |  PLAYER  OPPONENT  |\n"
              "     \\                  /\n"
              "      \\________________/\n");
}

static void showFightStats(const struct Fighter *player, int opponentHealth,
                           int round)
{
    gameWrite("\n--- CAGE FIGHT ---\nRound: ");
    gameWriteNumber(round);
    gameWrite("\nYour health: ");
    gameWriteNumber(player->health);
    gameWrite("\nYour stamina: ");
    gameWriteNumber(player->stamina);
    gameWrite("\nOpponent health: ");
    gameWriteNumber(opponentHealth);
    gameWrite("\n");
}

// Return 0 on end-of-input, otherwise play one attack or recovery action.
static int playerAttack(struct Fighter *player, int *opponentHealth,
                        int *playerDamage)
{
    const int skills[] = {player->strikingPower, player->wrestlingPower,
                          player->bjjPower};
    for (;;) {
        gameWrite("\n1. Strike\n2. Takedown\n3. Submission\n4. Recover\n");
        int choice = gameReadChoice(4);
        if (choice == 0) {
            return 0;
        }
        if (choice == 4) {
            int recovered = player->maxStamina - player->stamina;
            if (recovered > RECOVERY_AMOUNT) {
                recovered = RECOVERY_AMOUNT;
            }
            player->stamina += recovered;
            gameWrite("You recover stamina and do not attack this round.\n");
            return 1;
        }

        int skill = skills[choice - 1];
        int cost = staminaCost(skill);
        if (player->stamina < cost) {
            gameWrite("Not enough stamina. Choose another attack or recover.\n");
            continue;
        }

        player->stamina -= cost;
        if (rand() % 100 < attackSuccessRate(skill)) {
            *playerDamage += dealDamage(opponentHealth, ATTACK_DAMAGE);
            gameWrite("Your attack succeeds!\n");
        } else {
            gameWrite("Your attack misses.\n");
        }
        return 1;
    }
}

// A valid answer is the player's single defense attempt.
static int opponentAttack(struct Fighter *player, int *opponentHealth,
                          int *playerDamage, int *opponentDamage, int round)
{
    const struct Question *question = &trainingQuestions[round - 1];
    gameWrite("\nThe opponent attacks! Answer to defend and counter.\n");
    displayQuestion(question);
    int answer = gameReadChoice(4);
    if (answer == 0) {
        return 0;
    }
    if (isCorrectAnswer(question, answer)) {
        *playerDamage += dealDamage(opponentHealth, COUNTER_DAMAGE);
        gameWrite("Correct! You defend and land a counterattack.\n");
    } else {
        *opponentDamage += dealDamage(&player->health, OPPONENT_DAMAGE);
        gameWrite("Incorrect. The opponent lands an attack.\n");
    }
    return 1;
}

static struct FightResult determineFightResult(const struct Fighter *player,
                                               int opponentHealth,
                                               int playerDamage,
                                               int opponentDamage,
                                               int roundsCompleted)
{
    struct FightResult result;
    result.roundsCompleted = roundsCompleted;
    result.opponentHealth = opponentHealth;
    result.method = (opponentHealth == 0 || player->health == 0)
                    ? FIGHT_FINISH : FIGHT_DECISION;
    if (opponentHealth == 0) {
        result.outcome = FIGHT_WIN;
    } else if (player->health == 0) {
        result.outcome = FIGHT_LOSS;
    } else if (playerDamage > opponentDamage) {
        result.outcome = FIGHT_WIN;
    } else if (opponentDamage > playerDamage) {
        result.outcome = FIGHT_LOSS;
    } else {
        result.outcome = FIGHT_DRAW;
    }
    return result;
}

static void showFightResult(const struct Fighter *player, int opponentHealth,
                            const struct FightResult *result)
{
    if (result->outcome == FIGHT_WIN) {
        gameWrite("\nYou win by ");
        gameWrite(result->method == FIGHT_FINISH ? "finish!\n" : "decision!\n");
    } else if (result->outcome == FIGHT_LOSS) {
        gameWrite("\nOpponent wins by ");
        gameWrite(result->method == FIGHT_FINISH ? "finish.\n" : "decision.\n");
    } else {
        gameWrite("\nThe fight is a draw.\n");
    }
    gameWrite("Your health: ");
    gameWriteNumber(player->health);
    gameWrite("\nYour stamina: ");
    gameWriteNumber(player->stamina);
    gameWrite("\nOpponent health: ");
    gameWriteNumber(opponentHealth);
    gameWrite("\nRounds completed: ");
    gameWriteNumber(result->roundsCompleted);
    gameWrite("\n");
}

static int cageFight(struct Fighter *player, struct FightResult *result)
{
    int opponentHealth = OPPONENT_STARTING_HEALTH;
    int playerDamage = 0;
    int opponentDamage = 0;
    int roundsCompleted = 0;
    player->health = player->maxHealth;
    player->stamina = player->maxStamina;
    gameWrite("\nYou have rested and are ready to fight!\n");
    for (int round = 1; round <= MAX_ROUNDS; round++) {
        gameWrite("\nRound: ");
        gameWriteNumber(round);
        gameWrite("\n");
        displayCageFightArt();
        showFightStats(player, opponentHealth, round);
        if (!playerAttack(player, &opponentHealth, &playerDamage)) {
            return 0;
        }
        showFightStats(player, opponentHealth, round);
        if (opponentHealth == 0) {
            break;
        }
        if (!opponentAttack(player, &opponentHealth, &playerDamage,
                            &opponentDamage, round)) {
            return 0;
        }
        roundsCompleted++;
        showFightStats(player, opponentHealth, round);
        if (player->health == 0 || opponentHealth == 0) {
            break;
        }
    }
    *result = determineFightResult(player, opponentHealth, playerDamage,
                                   opponentDamage, roundsCompleted);
    return 1;
}

static int contractEligible(const struct Fighter *player,
                            const struct FightResult *result)
{
    return result->outcome == FIGHT_WIN || player->health >= CONTRACT_MIN_HEALTH;
}

static void displayContractEarnedArt(void)
{
    gameWrite("\n"
              "       __________________\n"
              "      /                  \\\n"
              " ____/  ________________  \\____\n"
              "|====| |                | |====|\n"
              "|====| |      UFC       | |====|\n"
              "|====| |   CONTRACT     | |====|\n"
              "|____| |________________| |____|\n"
              "      \\                  /\n"
              "       \\________________/\n"
              "\n"
              "      WELCOME TO THE UFC!\n");
}

static void displayContractDeniedArt(void)
{
    gameWrite("\n"
              "           _____\n"
              "          /     \\\n"
              "         | -   - |\n"
              "         |   ^   |\n"
              "          \\_===_/\n"
              "            /|\\\n"
              "           / | \\\n"
              "             |\n"
              "            / \\\n"
              "           /   \\\n"
              "\n"
              "       CONTRACT DENIED\n"
              "     Come back stronger.\n");
}

// Return 1 for a new fighter, 2 for the main menu, or 3 to exit.
static int contractDecision(const struct Fighter *player,
                            const struct FightResult *result,
                            int contractEarned)
{
    static const char *const styles[] = {"Striker", "Wrestler", "BJJ Guy"};
    static const char *const difficulties[] = {"Easy", "Normal", "Hard"};

    showFightResult(player, result->opponentHealth, result);
    gameWrite("\n--- UFC CONTRACT DECISION ---\n");
    if (contractEarned) {
        gameWrite("Congratulations! You earned a UFC contract!\n");
        if (result->outcome == FIGHT_LOSS) {
            gameWrite("Your performance impressed the UFC despite the loss.\n");
        } else if (result->outcome == FIGHT_DRAW) {
            gameWrite("Your performance impressed the UFC despite the draw.\n");
        }
        displayContractEarnedArt();
    } else {
        gameWrite("You did not receive a UFC contract. Your performance "
                  "did not meet the UFC's requirements.\n"
                  "Try again with a different training strategy.\n");
        displayContractDeniedArt();
    }

    gameWrite("\nFighting style: ");
    gameWrite(styles[player->fightingStyle - 1]);
    gameWrite("\nDifficulty: ");
    gameWrite(difficulties[player->difficulty - 1]);
    gameWrite("\nStriking power: ");
    gameWriteNumber(player->strikingPower);
    gameWrite("\nWrestling power: ");
    gameWriteNumber(player->wrestlingPower);
    gameWrite("\nBrazilian Jiu-Jitsu power: ");
    gameWriteNumber(player->bjjPower);
    gameWrite("\nRemaining health: ");
    gameWriteNumber(player->health);
    gameWrite("\nRemaining stamina: ");
    gameWriteNumber(player->stamina);
    gameWrite("\nTraining sessions completed: ");
    gameWriteNumber(player->trainingsCompleted);
    gameWrite("\nFight result: ");
    if (result->outcome == FIGHT_WIN) {
        gameWrite("Win");
    } else if (result->outcome == FIGHT_LOSS) {
        gameWrite("Loss");
    } else {
        gameWrite("Draw");
    }
    gameWrite("\nMethod: ");
    gameWrite(result->method == FIGHT_FINISH ? "Finish" : "Decision");
    gameWrite("\nRounds completed: ");
    gameWriteNumber(result->roundsCompleted);
    gameWrite("\n\n1. Create a New Fighter\n"
              "2. Return to Main Menu\n"
              "3. Exit Game\n");
    int choice = gameReadChoice(3);
    return choice == 0 ? 3 : choice;
}

static int lobby(struct Career *career)
{
    struct Fighter *player = &career->fighter;
    enum PlayerLocation location = LOCATION_LOBBY;
    for (;;) {
        displayLobbyMap(location);
        int choice = gameReadChoice(4);
        if (choice == 0) {
            return 3;
        }
        if (choice == 1) {
            trainingCenter(player);
        } else if (choice == 2) {
            showStats(player);
        } else if (choice == 4) {
            return 2;
        } else if (player->trainingsCompleted < 3) {
            gameWrite("Your coach won't let you continue until you finish "
                      "3 total training sessions.\n");
        } else {
            if (!cageFight(player, &career->fight)) {
                return 3;
            }
            career->contractEarned = contractEligible(player, &career->fight);
            career->status = GAME_COMPLETED;
            return contractDecision(player, &career->fight,
                                    career->contractEarned);
        }
    }
}

int main(void)
{
    // Seed the desktop game once. STM32 integration will need a seed source.
    srand((unsigned int)time(NULL));
    struct Career career = {0};
    int createNewFighter = 0;
    for (;;) {
        if (!createNewFighter) {
            displayMainMenuArt();
            int choice = gameReadChoice(3);
            if (choice == 0 || choice == 3) {
                gameWrite("Exiting the game. Goodbye!\n");
                return 0;
            }
            if (choice == 2) {
                if (career.status == NO_GAME) {
                    gameWrite("There is no game to continue.\n");
                    continue;
                }
                int next;
                if (career.status == GAME_COMPLETED) {
                    next = contractDecision(&career.fighter, &career.fight,
                                            career.contractEarned);
                } else {
                    next = lobby(&career);
                }
                if (next == 3) {
                    gameWrite("Exiting the game. Goodbye!\n");
                    return 0;
                }
                createNewFighter = (next == 1);
                continue;
            }
            if (career.status != NO_GAME) {
                gameWrite("Start a new game and replace your current career?\n"
                          "1. Yes\n2. No\n");
                int confirm = gameReadChoice(2);
                if (confirm == 0) {
                    return 0;
                }
                if (confirm == 2) {
                    continue;
                }
            }
        }
        createNewFighter = 0;

        displayFightingStyleMenu();
        int fightingStyle = gameReadChoice(3);
        if (fightingStyle == 0) {
            return 0;
        }

        gameWrite("\nChoose Difficulty:\n"
                  "1. Easy\n2. Normal\n3. Hard\n");
        int difficulty = gameReadChoice(3);
        if (difficulty == 0) {
            return 0;
        }

        career = (struct Career){0};
        career.fighter = createFighter(fightingStyle, difficulty);
        career.status = GAME_IN_PROGRESS;
        gameWrite("\nFighter Created!\nNext stop: Lobby!\n");
        int next = lobby(&career);
        if (next == 3) {
            gameWrite("Exiting the game. Goodbye!\n");
            return 0;
        }
        createNewFighter = (next == 1);
    }
}
