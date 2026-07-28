#include "stm32l4xx.h"
#include "stm32l4xx_nucleo.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

#ifdef __GNUC__
#define PUTCHAR_PROTOTYPE int __io_putchar(int ch)
#define GETCHAR_PROTOTYPE int __io_getchar(void)
#else
#define PUTCHAR_PROTOTYPE int fputc(int ch, FILE *f)
#define GETCHAR_PROTOTYPE int fgetc(FILE *f)
#endif

PUTCHAR_PROTOTYPE {
    if (ch == '\n') {
        while (!(USART2->ISR & USART_ISR_TXE));
        USART2->TDR = '\r';
    }
    while (!(USART2->ISR & USART_ISR_TXE));
    USART2->TDR = (ch & 0xFF);
    return ch;
}

GETCHAR_PROTOTYPE {
    if (USART2->ISR & USART_ISR_ORE) {
        USART2->ICR |= USART_ICR_ORECF;
    }

    while (!(USART2->ISR & USART_ISR_RXNE)) {
        if (USART2->ISR & USART_ISR_ORE) {
            USART2->ICR |= USART_ICR_ORECF;
        }
    }
    return (uint8_t)(USART2->RDR & 0xFF);
}

void get_line(char *buffer, int max_len) {
    int i = 0;
    while (i < max_len - 1) {
        int c = __io_getchar();

        // Handle backspace
        if (c == '\b' || c == 127) {
            if (i > 0) {
                i--;
                __io_putchar('\b');
                __io_putchar(' ');
                __io_putchar('\b');
            }
            continue;
        }

        // Handle Enter
        if (c == '\n' || c == '\r') {
            __io_putchar('\n');
            break;
        }

        __io_putchar(c);
        buffer[i++] = (char)c;
    }
    buffer[i] = '\0';
}
int read_int(void) {
    char line[16];
    while (1) {
        get_line(line, sizeof(line));
        if (line[0] != '\0') {
            return atoi(line);
        }
    }
}

void UART2_Init(void) {
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_USART2EN;

    GPIOA->MODER &= ~(GPIO_MODER_MODE2 | GPIO_MODER_MODE3);
    GPIOA->MODER |= (2 << GPIO_MODER_MODE2_Pos) | (2 << GPIO_MODER_MODE3_Pos);
    GPIOA->AFR[0] &= ~((0xF << GPIO_AFRL_AFSEL2_Pos) | (0xF << GPIO_AFRL_AFSEL3_Pos));
    GPIOA->AFR[0] |= (7 << GPIO_AFRL_AFSEL2_Pos) | (7 << GPIO_AFRL_AFSEL3_Pos);

    USART2->BRR = 35; // 115200 Baud @ 4MHz
    USART2->CR1 |= USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

// ENUMS & STRUCTURES
typedef enum { EASY = 1, HARD = 2 } Difficulty;

typedef struct {
    char name[32];
    char class_name[32];
    int mana;
    int max_mana;
    int energy;
    int max_energy;
    int attention;
    int credits;
    bool has_vial;
    bool has_clue;
    bool has_altar_key;
    Difficulty difficulty;
} Player;

typedef struct {
    int hp;
    int max_hp;
    int base_damage;
    const char *name;
} Enemy;

Player saved_game_state;
bool has_save = false;

// Function Prototypes
void main_menu(void);
void start_game(bool is_continue);
void character_creation(Player *p);
void select_difficulty(Player *p);
void print_stats(const Player *p);
void display_map(int area_id, int px, int py);
void print_ascii_item(const char *item_name);
void game_over(const char *reason);
void victory_screen(const Player *p, int ending_num);
void combat_loop(Player *p, Enemy *e);

bool puzzle_office_safe(void);
bool puzzle_altar_lock(Player *p);
bool puzzle_grimoire_riddle(void);

int main(void) {
    UART2_Init();
    setvbuf(stdout, NULL, _IONBF, 0);

    while (1) {
        main_menu();
    }
    return 0;
}

void main_menu(void) {
    printf("\n=========================================\n");
    printf("     MAGIC DETECTIVE: MIDNIGHT MANA      \n");
    printf("=========================================\n");
    printf(" 1. Start New Game\n");
    printf(" 2. Continue\n");
    printf(" 3. Quit\n");
    printf("=========================================\n");
    printf("Choice: ");

    int choice = read_int();

    switch (choice) {
        case 1:
            start_game(false);
            break;
        case 2:
            if (has_save) {
                printf("\nLoading saved game state for %s...\n", saved_game_state.name);
                start_game(true);
            } else {
                printf("\n[!] No saved game found. Please start a new game.\n");
            }
            break;
        case 3:
            printf("\nExiting game. Farewell, Detective!\n");
            exit(0);
        default:
            printf("\nInvalid option.\n");
    }
}

void character_creation(Player *p) {
    printf("\n--- CHARACTER CREATION ---\n");
    printf("Enter Detective Name: ");
    get_line(p->name, sizeof(p->name));

    printf("\nSelect Archetype:\n");
    printf("1. Arcane Sleuth (+30 Max Mana)\n");
    printf("2. Street Enforcer (+30 Max Energy)\n");
    printf("3. Shadow Weaver (Balanced)\n");
    printf("Choice: ");

    int class_choice = read_int();

    p->has_vial = false;
    p->has_clue = false;
    p->has_altar_key = false;
    p->attention = 0;
    p->credits = 100;

    switch (class_choice) {
        case 1:
            strcpy(p->class_name, "Arcane Sleuth");
            p->max_mana = 130;
            p->max_energy = 100;
            break;
        case 2:
            strcpy(p->class_name, "Street Enforcer");
            p->max_mana = 100;
            p->max_energy = 130;
            break;
        case 3:
        default:
            strcpy(p->class_name, "Shadow Weaver");
            p->max_mana = 100;
            p->max_energy = 100;
            break;
    }
}

void select_difficulty(Player *p) {
    printf("\n--- SELECT DIFFICULTY ---\n");
    printf("1. Easy   (Full starting stats)\n");
    printf("2. Hard   (Resource scarcity, harder enemies)\n");
    printf("Choice: ");

    int diff = read_int();

    if (diff == 2) {
        p->difficulty = HARD;
        p->mana = p->max_mana - 20;
        p->energy = p->max_energy - 20;
        p->credits = 50;
        printf("\n[Hard Mode Active: Resources reduced]\n");
    } else {
        p->difficulty = EASY;
        p->mana = p->max_mana;
        p->energy = p->max_energy;
        printf("\n[Easy Mode Active: Full stats]\n");
    }
}

void print_ascii_item(const char *item_name) {
    if (strcmp(item_name, "vial") == 0) {
        printf("\n  [ITEM ACQUIRED: PURPLE RESIDUE VIAL]\n");
        printf("         .______.\n");
        printf("         \\      '\n");
        printf("         .------.\n");
        printf("         (______),\n");
        printf("         <______>\n");
        printf("          )    (\n");
        printf("         /  _.- \\\n");
        printf("        /        \\\n");
        printf("       /          \\\n");
        printf("     .- .--.   .--. -.\n");
        printf("    :  ,    -.-    :  :\n");
        printf("    |                |\n");
        printf("    :                :\n");
        printf("     \\              /\n");
        printf("      \\            ' SSt\n");
        printf("       '..______..'\n\n");
    } else if (strcmp(item_name, "key") == 0) {
        printf("\n  [ITEM ACQUIRED: ALTAR KEY]\n");
        printf("       ooo,      .----.\n");
        printf("     o    o    /      |\\\n");
        printf("   o      'oooo()     |   __________________\n");
        printf("    \\ oo   o    \\     |/                    )\n");
        printf("       'ooo'     '----'     |  |  |--|     /\n");
        printf("                            \"_\"   |__|    /\n");
        printf("                                       hjw\n\n");
    } else if (strcmp(item_name, "grimoire") == 0) {
        printf("\n  [ITEM SECURED: FORBIDDEN GRIMOIRE]\n");
        printf("    ____________________\n");
        printf("   /                   /|\n");
        printf("  /    MIDNIGHT MANA  //\n");
        printf(" /     *( * v * )*   //\n");
        printf("/___________________//\n");
        printf("|___________________|/\n\n");
    }
}

void display_map(int area_id, int px, int py) {
    printf("\n-----------------------------------------\n");
    if (area_id == 1) {
        printf(" AREA 1: DETECTIVE'S OFFICE\n");
        printf(" +-----------------+\n");
        for (int y = 0; y < 4; y++) {
            printf(" | ");
            for (int x = 0; x < 5; x++) {
                if (x == px && y == py) printf("@ ");
                else if (x == 1 && y == 0) printf("S ");
                else if (x == 4 && y == 1) printf("C ");
                else if (x == 2 && y == 3) printf("D ");
                else printf(". ");
            }
            printf("|\n");
        }
        printf(" +-----------------+\n");
        printf(" MAP LEGEND: @ = Player | S = Safe | C = Coffee/Rent | D = Door\n");
    } else {
        printf(" AREA 2: NEON ALLEY\n");
        printf(" +-----------------+\n");
        for (int y = 0; y < 4; y++) {
            printf(" | ");
            for (int x = 0; x < 5; x++) {
                if (x == px && y == py) printf("@ ");
                else if (x == 0 && y == 2) printf("V ");
                else if (x == 3 && y == 0) printf("G ");
                else printf(". ");
            }
            printf("|\n");
        }
        printf(" +-----------------+\n");
        printf(" MAP LEGEND: @ = Player | V = Dumpster (Vial) | G = Goblin\n");
    }
    printf("-----------------------------------------\n");
}

bool puzzle_office_safe(void) {
    printf("\n=== PUZZLE 1: DESK SAFE COMBINATION ===\n");
    printf("Inscription: 'First digit is 2. Second digit is double the first. Third is sum of both.'\n");
    printf("Enter 3-digit combination: ");

    int code = read_int();
    if (code == 246) {
        printf("-> [SUCCESS] Safe opened! (+50 Credits)\n");
        return true;
    } else {
        printf("-> [FAIL] Incorrect combination!\n");
        return false;
    }
}

bool puzzle_altar_lock(Player *p) {
    printf("\n=== PUZZLE 2: CURSED ALTAR GLYPH LOCK ===\n");
    printf("1. Solve Rune Sequence (Free)\n");
    printf("2. Force-Dispel Barrier (-30 Mana, +40 Attention)\n");
    printf("Choice: ");

    int choice = read_int();

    if (choice == 1) {
        printf("\n'Fire melts Ice, Ice stops Arcane, Arcane snuffs Fire.'\n");
        printf("Select rune to counteract Arcane: 1. Fire | 2. Ice | 3. Arcane\nChoice: ");
        int rune = read_int();
        if (rune == 2) {
            printf("-> [SUCCESS] Barrier neutralizes!\n");
            return true;
        } else {
            int dmg = (p->difficulty == HARD) ? 35 : 20;
            printf("-> [FAIL] Arcane feedback strikes! (-%d Energy)\n", dmg);
            p->energy -= dmg;
            if (p->energy < 0) p->energy = 0;
            return false;
        }
    } else {
        p->mana = (p->mana >= 30) ? (p->mana - 30) : 0;
        p->attention += 40;
        printf("-> Dispel unseals the barrier (-30 Mana, +40 Attention)!\n");
        return true;
    }
}

bool puzzle_grimoire_riddle(void) {
    printf("\n=== PUZZLE 3: THE GRIMOIRE RIDDLE ===\n");
    printf("'I speak without a mouth and hear without ears. I have no body, but come alive with wind. What am I?'\n");
    printf("1. A Shadow\n2. An Echo\n3. A Flame\nChoice: ");

    int riddle_choice = read_int();

    if (riddle_choice == 2) {
        printf("-> [SUCCESS] Riddle solved!\n");
        return true;
    } else {
        printf("-> [FAIL] Trap triggered!\n");
        return false;
    }
}

void start_game(bool is_continue) {
    Player player;

    if (is_continue) {
        player = saved_game_state;
    } else {
        character_creation(&player);
        select_difficulty(&player);
    }

    saved_game_state = player;
    has_save = true;

    int choice;

    // --- SCENE 1: DETECTIVE'S OFFICE ---
    printf("\n=========================================\n");
    printf("   SCENE 1: DETECTIVE'S OFFICE           \n");
    printf("=========================================\n");

    int office_x = 0, office_y = 0;
    bool safe_unlocked = false;

    while (1) {
        display_map(1, office_x, office_y);
        print_stats(&player);
        printf("Actions:\n1. Search Safe (Pos: 1,0)\n2. Desk / Drink Coffee (Pos: 4,1)\n3. Door (Interact with Madame Vandamar) (Pos: 2,3)\nChoice: ");
        choice = read_int();

        if (choice == 1) {
            office_x = 1; office_y = 0;
            if (!safe_unlocked && puzzle_office_safe()) {
                player.credits += 50;
                safe_unlocked = true;
            } else if (safe_unlocked) {
                printf("The safe is empty.\n");
            }
        } else if (choice == 2) {
            office_x = 4; office_y = 1;
            printf("\nYou examine the Rent Notice and drink warm coffee (+10 Energy)!\n");
            player.energy = (player.energy + 10 > player.max_energy) ? player.max_energy : player.energy + 10;
        } else if (choice == 3) {
            office_x = 2; office_y = 3;
            printf("\n--- Dialogue: Madame Vandamar ---\n");
            printf("1. Respond Professionally\n2. Cast Mind-Read (-15 Mana, +20 Attention)\nChoice: ");
            int d_choice = read_int();
            if (d_choice == 2) {
                player.mana = (player.mana >= 15) ? (player.mana - 15) : 0;
                player.attention += 20;
                printf("\nYou read her mind... (-15 Mana, +20 Attention)\n");
            } else {
                printf("\nYou respond professionally.\n");
            }
            break;
        }
    }

    // --- SCENE 2: NEON ALLEY ---
    printf("\n=========================================\n");
    printf("   SCENE 2: NEON ALLEY                   \n");
    printf("=========================================\n");

    int alley_x = 0, alley_y = 0;
    while (!player.has_clue) {
        display_map(2, alley_x, alley_y);
        print_stats(&player);
        printf("Actions:\n1. Dumpster (Pos: 0,2)\n2. Shadowy Figure (Grubby the Goblin) (Pos: 3,0)\nChoice: ");
        choice = read_int();

        if (choice == 1) {
            alley_x = 0; alley_y = 2;
            if (!player.has_vial) {
                player.has_vial = true;
                print_ascii_item("vial");
            } else {
                printf("The dumpster holds nothing else.\n");
            }
        } else if (choice == 2) {
            alley_x = 3; alley_y = 0;
            printf("\n--- Dialogue: Grubby the Goblin ---\n");
            printf("1. Pay 50 Credits Bribe\n2. Cast Intimidate (-10 Mana, +30 Attention)\nChoice: ");
            int g_choice = read_int();

            if (g_choice == 1 && player.credits >= 50) {
                player.credits -= 50;
                player.has_clue = true;
                printf("Grubby takes the credits and gives you the Red Dragon Shop lead!\n");
            } else {
                player.mana = (player.mana >= 10) ? (player.mana - 10) : 0;
                player.attention += 30;
                player.has_clue = true;
                printf("You intimidate Grubby! He squeals and gives you the Red Dragon Shop lead!\n");
            }
        }
    }

    // ATTENTION CHECK
    if (player.attention >= 50) {
        printf("\n[ATTENTION CHECK (>=50%%)] Rogue Mana Hound spawned!\n");
        Enemy hound = {
            .hp = (player.difficulty == HARD) ? 60 : 50,
            .max_hp = 50,
            .base_damage = (player.difficulty == HARD) ? 25 : 20,
            .name = "Rogue Mana Hound"
        };
        combat_loop(&player, &hound);
    }

    // --- SCENE 3: RED DRAGON SHOP & CURSED ALTAR ---
    printf("\n=========================================\n");
    printf("   SCENE 3: RED DRAGON SHOP & ALTAR      \n");
    printf("=========================================\n");

    if (player.has_vial) {
        printf("Alchemist Malakar sees the vial!\n");
        printf("1. Barter with Malakar\n2. Cast Magic Strike\nChoice: ");
        int m_choice = read_int();
        if (m_choice == 1) {
            printf("\nMalakar flees and drops the Altar Key!\n");
            player.has_altar_key = true;
            print_ascii_item("key");
        } else {
            Enemy gargoyle = {
                .hp = (player.difficulty == HARD) ? 75 : 60,
                .max_hp = 60,
                .base_damage = (player.difficulty == HARD) ? 35 : 25,
                .name = "Animated Gargoyle"
            };
            combat_loop(&player, &gargoyle);
            player.has_altar_key = true;
            print_ascii_item("key");
        }
    } else {
        printf("\nWithout the vial, Malakar flees, leaving the Altar Key!\n");
        player.has_altar_key = true;
        print_ascii_item("key");
    }

    // SUB-SCENE: CURSED ALTAR
    printf("\nEntering Cursed Altar taking toll (-30 Mana, +40 Attention, -20 Energy)...\n");
    player.mana = (player.mana >= 30) ? (player.mana - 30) : 0;
    player.attention += 40;
    player.energy -= 20;

    if (player.energy <= 0 || player.mana < 0) {
        game_over("Exhausted from Altar hazard!");
        return;
    }

    puzzle_altar_lock(&player);
    if (player.energy <= 0 || player.mana < 0) {
        game_over("Died from Altar lock trap!");
        return;
    }

    printf("\n--- Grimioire Interaction ---\n");
    printf("1. Dispel Curse (-40 Mana)\n2. Pick Lock\nChoice: ");
    int g_action = read_int();

    if (g_action == 1) {
        player.mana = (player.mana >= 40) ? (player.mana - 40) : 0;
        printf("Curse dispelled!\n");
    } else {
        bool riddle_passed = puzzle_grimoire_riddle();
        if (!riddle_passed) {
            int trap_dmg = (player.difficulty == HARD) ? 40 : 30;
            player.energy -= trap_dmg;
            printf("Trap active! (-%d Energy)\n", trap_dmg);
        }
    }

    // FINAL RESOLUTION EVALUATION
    if (player.energy <= 0 || player.mana < 0) {
        game_over("Resources depleted at resolution!");
    } else if (!player.has_clue) {
        victory_screen(&player, 1);
    } else if (player.attention > 80) {
        victory_screen(&player, 2);
    } else {
        print_ascii_item("grimoire");
        victory_screen(&player, 3);
    }
}

void combat_loop(Player *p, Enemy *e) {
    printf("\n--- COMBAT ENCOUNTER vs %s ---\n", e->name);
    while (e->hp > 0 && p->energy > 0) {
        print_stats(p);
        printf("Enemy HP: %d/%d\n", e->hp, e->max_hp);
        printf("1. Cast Shield (-15 Mana, Block 100%% damage)\n");
        printf("2. Physical Dodge (-20 Energy, Block 50%% damage)\n");
        printf("3. Magic Blast (-25 Mana, +20 Attention, Deal 30 DMG)\n");
        printf("Choice: ");
        int act = read_int();

        if (act == 1) {
            if (p->mana >= 15) {
                p->mana -= 15;
                printf("Shield mitigates all damage!\n");
            } else {
                printf("Not enough Mana! Struck for %d damage.\n", e->base_damage);
                p->energy -= e->base_damage;
            }
        } else if (act == 2) {
            p->energy -= 20;
            int mitigated_dmg = e->base_damage / 2;
            p->energy -= mitigated_dmg;
            printf("Dodge reduced hit to %d damage!\n", mitigated_dmg);
        } else if (act == 3) {
            if (p->mana >= 25) {
                p->mana -= 25;
                p->attention += 20;
                e->hp -= 30;
                p->energy -= e->base_damage;
                printf("Magic Blast hits for 30 DMG! Took %d damage.\n", e->base_damage);
            } else {
                printf("Not enough Mana!\n");
            }
        }

        if (p->mana < 0) p->mana = 0;
        if (p->energy <= 0) {
            game_over("Defeated in combat!");
            return;
        }
    }
    printf("*** VICTORY IN COMBAT! ***\n\n");
}

void print_stats(const Player *p) {
    printf("-> [%s (%s) | Mana: %d/%d | Energy: %d/%d | Attn: %d%% | Credits: %d]\n",
           p->name, p->class_name, p->mana, p->max_mana, p->energy, p->max_energy, p->attention, p->credits);
}

void game_over(const char *reason) {
    printf("\n=========================================\n");
    printf("               GAME OVER                 \n");
    printf("=========================================\n");
    printf("Reason: %s\n", reason);
    printf("=========================================\n");
    printf("Press Enter key to return to menu...");

    char dummy[4];
    get_line(dummy, sizeof(dummy));
}

void victory_screen(const Player *p, int ending_num) {
    printf("\n===================================================\n");
    if (ending_num == 1) {
        printf("   [ENDING 1: DEAD END]                            \n");
        printf("   You cleared the altar, but missed critical clues. \n");
    } else if (ending_num == 2) {
        printf("   [ENDING 2: ARRESTED]                            \n");
        printf("   Attention was too high (%d%%)! Enforcers caught you.\n", p->attention);
    } else {
        printf("   [ENDING 3: CASE SOLVED]                         \n");
        printf("   Detective %s cracked the mystery & paid rent!\n", p->name);
    }
    printf("===================================================\n");
    printf("  Final Mana: %d/%d | Energy: %d/%d | Attention: %d%%\n",
           p->mana, p->max_mana, p->energy, p->max_energy, p->attention);
    printf("===================================================\n\n");
    printf("Press Enter key to return to main menu...");

    char dummy[4];
    get_line(dummy, sizeof(dummy));
}
