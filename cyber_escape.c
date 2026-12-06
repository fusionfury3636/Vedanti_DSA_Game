/*
 * Cyber Escape: a fictional network puzzle.
 * Terminal build: cc -std=c11 -Wall -Wextra cyber_escape.c -o cyber_escape
 * The browser builds the same game engine with -DBROWSER and WebAssembly.
 */
enum {
    NODE_COUNT = 18, START = 12, MAIN_SERVER = 17,
    MAX_NEIGHBORS = 5, STACK_CAPACITY = 256, STARTING_HINTS = 3
};

enum { CLIENT, BACKUP, MAIN };
enum { IDLE, CHECKPOINT, ROUTE_CHALLENGE, VICTORY };
enum { INVALID, WRONG, MOVED, CHALLENGE_PASSED, WON, STACK_FULL };

typedef struct {
    const char *id;
    const char *name;
    int type;
    int x, y;                 /* Coordinates for the browser map. */
} Machine;

static const Machine machines[NODE_COUNT] = {
    {"C01", "Admin Desk",       CLIENT, 620, 101},
    {"C02", "Build Station",    CLIENT, 621, 206},
    {"C03", "Design Station",   CLIENT, 625, 322},
    {"C04", "Lab Terminal",     CLIENT, 485, 353},
    {"C05", "Analytics Desk",   CLIENT, 469,  67},
    {"C06", "Dev Terminal",      CLIENT, 482, 159},
    {"C07", "QA Station",        CLIENT, 494, 260},
    {"C08", "Support Desk",      CLIENT, 339, 110},
    {"C09", "Ops Terminal",      CLIENT, 337, 216},
    {"C10", "Training Desk",     CLIENT, 340, 320},
    {"C11", "West Workstation",  CLIENT, 195, 144},
    {"C12", "East Workstation",  CLIENT, 190, 287},
    {"C13", "Last Client",       CLIENT,  72, 215},
    {"B01", "Archive Backup",   BACKUP, 745,  74},
    {"B02", "Mirror Backup",    BACKUP, 755, 159},
    {"B03", "Cold Storage",     BACKUP, 746, 268},
    {"B04", "Recovery Backup",  BACKUP, 751, 357},
    {"M01", "Main Server",         MAIN, 891, 216}
};

/* Each row of the adjacency list holds the neighbors of one machine. */
static int adjacent[NODE_COUNT][MAX_NEIGHBORS];
static int degree[NODE_COUNT];

static const int links[][2] = {
    {12, 10}, {12, 11},
    {10, 7}, {10, 8}, {11, 8}, {11, 9},
    {7, 4}, {8, 4}, {8, 5}, {8, 6}, {9, 6}, {9, 3},
    {4, 0}, {4, 5}, {5, 0}, {5, 1}, {6, 1}, {6, 2}, {3, 2},
    {0, 13}, {1, 14}, {1, 15}, {2, 15}, {2, 16},
    {13, 14}, {14, 17}, {15, 16}, {16, 17}
};

typedef struct {
    const char *topic;
    const char *prompt;
    const char *choices[4];
    int answer;               /* Zero-based index into choices. */
    const char *hint;
} Question;

static const Question questions[NODE_COUNT] = {
    {"Hash tables", "What is it called when two keys map to the same bucket?",
     {"A rotation", "A collision", "A traversal", "A partition"}, 1,
     "Think of two different objects arriving at the same spot."},
    {"Binary search", "What must be true of an array before you can use binary search?",
     {"It must have an even length", "It must contain no duplicate values",
      "It must be sorted", "It must be stored in a queue"}, 2,
     "Each comparison must tell you which half to discard."},
    {"Linked lists", "What does the next pointer of the last node in a non-circular singly linked list hold?",
     {"NULL", "The first node", "The previous node", "Its own address"}, 0,
     "The pointer indicates that the list has ended."},
    {"Big O notation", "What is the worst-case time complexity of linear search on n items?",
     {"O(1)", "O(log n)", "O(n log n)", "O(n)"}, 3,
     "In the worst case you check every item once."},
    {"Trees", "Which traversal visits a node before its left and right subtrees?",
     {"Postorder", "Preorder", "Inorder", "Reverse inorder"}, 1,
     "The name indicates that the root is processed first."},
    {"Sorting", "Which algorithm repeatedly swaps adjacent out-of-order elements?",
     {"Merge sort", "Counting sort", "Bubble sort", "Selection sort"}, 2,
     "Larger values move toward the end one neighboring position at a time."},
    {"Heaps", "Which element is always at the root of a min-heap?",
     {"The smallest element", "The largest element", "The newest element", "The median element"}, 0,
     "Each parent is less than or equal to its children."},
    {"Arrays", "How long does it take to access an array element by a valid index?",
     {"O(log n)", "O(n)", "O(n squared)", "O(1)"}, 3,
     "The index directly gives the element's offset in memory."},
    {"Graphs", "What is the degree of a vertex in an undirected graph?",
     {"The length of the longest path", "The number of edges incident to it",
      "The number of vertices in the graph", "The vertex's index"}, 1,
     "Count the connections that touch that vertex."},
    {"Recursion", "What stops a recursive function from calling itself forever?",
     {"A queue", "An extra argument", "A base case", "A global variable"}, 2,
     "This is the condition that lets the function return without recursing."},
    {"Stacks", "Which rule describes the order in which a stack removes items?",
     {"Last in, first out", "First in, first out", "Smallest item first", "Random order"}, 0,
     "Think of taking the top plate off a pile."},
    {"Queues", "Which item does a standard queue remove first?",
     {"The newest item", "The highest-priority item", "The largest item", "The oldest item"}, 3,
     "Think of the person who has been waiting at the front of a line."},
    {"Graphs", "What information does an adjacency list store for each vertex?",
     {"The shortest path to the goal", "The vertices directly connected to it",
      "Every possible path", "All vertices in the graph"}, 1,
     "Look at where the lines from the vertex end."},
    {"Graph traversal", "Which data structure supports iterative depth-first search?",
     {"A priority queue", "A hash table", "A stack", "A sorted array"}, 2,
     "Explore the most recently discovered branch first."},
    {"Breadth-first search", "When should a vertex be marked visited in BFS to avoid duplicate enqueues?",
     {"When it is enqueued", "After the entire search", "Only when it is the goal",
      "After its last neighbor is processed"}, 0,
     "Record the vertex as soon as it enters the queue."},
    {"Graph storage", "For an undirected graph, what is the space complexity of its adjacency list?",
     {"O(V squared)", "O(V times E)", "O(log V)", "O(V + E)"}, 3,
     "Count one list per vertex and two entries per edge."},
    {"Shortest paths", "What does BFS minimize when every edge has equal cost?",
     {"The largest vertex ID", "The number of edges traversed", "The size of the graph",
      "The number of neighbors at the destination"}, 1,
     "Each BFS layer is one more connection away from the start."},
    {"Breadth-first search", "Which data structure lets BFS visit vertices in order of distance?",
     {"A stack", "A min-heap", "A FIFO queue", "A binary search tree"}, 2,
     "Earlier arrivals should be processed before more recently discovered vertices."}
};

typedef struct {
    int nodes[NODE_COUNT];
    int length;
} Route;

static Route routes[2];       /* A longer detour, then a shortest route. */

typedef struct {
    int stack[STACK_CAPACITY];
    int size;
    int unlocked[NODE_COUNT];
    int revealed_hint[NODE_COUNT];
    int unlocked_count;
    int hints;
    int points;
    int started_at;
    int finished_at;
    int challenge_passed;
    int target;              /* -1 when no checkpoint is pending. */
    int screen;
} Game;

static Game game;

/* BFS puts each node in the FIFO queue at most once.
 * Parent pointers reconstruct the route from the goal back to the start.
 * The two optional exclusions let us construct a longer backup route.
 */
static void bfs(int start, int goal, int excluded_a, int excluded_b, Route *route)
{
    int queue[NODE_COUNT];
    int parent[NODE_COUNT];
    int front = 0;
    int rear = 0;
    route->length = 0;

    for (int i = 0; i < NODE_COUNT; ++i) parent[i] = -1;
    parent[start] = start;
    queue[rear++] = start;

    while (front < rear) {
        int node = queue[front++];
        if (node == goal) break;

        for (int i = 0; i < degree[node]; ++i) {
            int next = adjacent[node][i];
            if (parent[next] == -1 && next != excluded_a && next != excluded_b) {
                parent[next] = node;
                queue[rear++] = next;
            }
        }
    }

    if (parent[goal] == -1) return;
    for (int node = goal; ; node = parent[node]) {
        route->nodes[route->length++] = node;
        if (node == start) break;
    }

    for (int i = 0; i < route->length / 2; ++i) {
        int last = route->length - 1 - i;
        int node = route->nodes[i];
        route->nodes[i] = route->nodes[last];
        route->nodes[last] = node;
    }
}

void reset_game(int now)
{
    for (int i = 0; i < NODE_COUNT; ++i) {
        degree[i] = 0;
        game.unlocked[i] = 0;
        game.revealed_hint[i] = 0;
    }

    for (unsigned i = 0; i < sizeof links / sizeof links[0]; ++i) {
        int a = links[i][0];
        int b = links[i][1];
        adjacent[a][degree[a]++] = b;
        adjacent[b][degree[b]++] = a;
    }

    bfs(START, MAIN_SERVER, -1, -1, &routes[1]);

    /* The detour enters through Archive Backup, then Mirror Backup. */
    enum { ARCHIVE = 13, MIRROR = 14 };
    bfs(START, ARCHIVE, MIRROR, MAIN_SERVER, &routes[0]);
    routes[0].nodes[routes[0].length++] = MIRROR;
    routes[0].nodes[routes[0].length++] = MAIN_SERVER;

    game.size = 1;
    game.stack[0] = START;
    game.unlocked[START] = 1;
    game.unlocked_count = 1;
    game.hints = STARTING_HINTS;
    game.points = 0;
    game.started_at = now;
    game.finished_at = now;
    game.challenge_passed = 0;
    game.target = -1;
    game.screen = IDLE;
}

int current_node(void) { return game.stack[game.size - 1]; }
int stack_size(void) { return game.size; }
int stack_node(int i) { return game.stack[i]; }
int unlocked_count(void) { return game.unlocked_count; }
int is_unlocked(int node) { return game.unlocked[node]; }
int hints_left(void) { return game.hints; }
int score(void) { return game.points < 0 ? 0 : game.points; }
int screen(void) { return game.screen; }
int target_node(void) { return game.target; }
int challenge_passed(void) { return game.challenge_passed; }
int elapsed_seconds(int now)
{
    int end = game.screen == VICTORY ? game.finished_at : now;
    return end >= game.started_at ? end - game.started_at : 0;
}

int node_count(void) { return NODE_COUNT; }
int link_count(void) { return (int)(sizeof links / sizeof links[0]); }
const char *node_id(int node) { return machines[node].id; }
const char *node_name(int node) { return machines[node].name; }
int node_type(int node) { return machines[node].type; }
int node_x(int node) { return machines[node].x; }
int node_y(int node) { return machines[node].y; }
int neighbor_count(int node) { return degree[node]; }
int neighbor(int node, int index) { return adjacent[node][index]; }
int route_length(int choice) { return routes[choice].length; }
int route_node(int choice, int index) { return routes[choice].nodes[index]; }

const char *question_topic(int node) { return questions[node].topic; }
const char *question_text(int node) { return questions[node].prompt; }
const char *question_choice(int node, int choice) { return questions[node].choices[choice]; }
const char *question_hint(void)
{
    return game.target >= 0 && game.revealed_hint[game.target]
        ? questions[game.target].hint : "";
}

int can_travel(int destination)
{
    int current = current_node();
    for (int i = 0; i < degree[current]; ++i) {
        if (adjacent[current][i] == destination) return 1;
    }
    return 0;
}

int attempt_travel(int destination)
{
    if (game.screen != IDLE || !can_travel(destination)) return INVALID;
    if (game.size == STACK_CAPACITY) return STACK_FULL;

    game.target = destination;
    if (destination == MAIN_SERVER && !game.challenge_passed)
        game.screen = ROUTE_CHALLENGE;
    else
        game.screen = CHECKPOINT;
    return game.screen;
}

int answer_checkpoint(int choice, int now)
{
    if (game.screen != CHECKPOINT || choice < 0 || choice >= 4) return INVALID;

    int node = game.target;
    if (questions[node].answer != choice) {
        game.points -= 15;
        return WRONG;
    }

    if (!game.unlocked[node]) {
        game.unlocked[node] = 1;
        ++game.unlocked_count;
        game.points += 100;
    }

    game.stack[game.size++] = node;      /* Push the destination. */
    game.target = -1;
    if (node == MAIN_SERVER) {
        game.finished_at = now;
        game.screen = VICTORY;
        return WON;
    }

    game.screen = IDLE;
    return MOVED;
}

int use_hint(void)
{
    if (game.screen != CHECKPOINT) return 0;
    if (game.revealed_hint[game.target]) return 1;
    if (game.hints == 0) return 0;

    --game.hints;
    game.points -= 10;
    game.revealed_hint[game.target] = 1;
    return 1;
}

int go_back(void)
{
    if (game.screen != IDLE || game.size <= 1) return 0;
    --game.size;                       /* Pop the current location. */
    return 1;
}

int open_challenge(void)
{
    if (game.screen != IDLE) return 0;
    game.screen = ROUTE_CHALLENGE;
    return 1;
}

int answer_challenge(int choice)
{
    if (game.screen != ROUTE_CHALLENGE || choice < 0 || choice > 1)
        return INVALID;

    /* routes[1] was found by running BFS over the full adjacency list. */
    if (routes[choice].length != routes[1].length) {
        if (!game.challenge_passed) game.points -= 15;
        return WRONG;
    }

    if (!game.challenge_passed) {
        game.points += 150;
        game.challenge_passed = 1;
    }
    game.screen = game.target == MAIN_SERVER ? CHECKPOINT : IDLE;
    return CHALLENGE_PASSED;
}

void close_screen(void)
{
    if (game.screen == CHECKPOINT || game.screen == ROUTE_CHALLENGE) {
        game.target = -1;
        game.screen = IDLE;
    }
}

#ifndef BROWSER
#include <stdio.h>
#include <string.h>
#include <time.h>

static int now(void)
{
    /* Use seconds relative to launch so the value fits comfortably in int. */
    static time_t launch;
    time_t current = time(NULL);
    if (launch == 0) launch = current;
    return (int)difftime(current, launch);
}

static void print_graph(void)
{
    puts("\nNetwork map (adjacency list)");
    for (int node = 0; node < NODE_COUNT; ++node) {
        const char *marker = node == current_node() ? " [CURRENT]"
            : node == MAIN_SERVER ? " [GOAL]" : "";
        printf("%s %-17s%s:", node_id(node), node_name(node), marker);
        for (int i = 0; i < neighbor_count(node); ++i)
            printf(" %s", node_id(neighbor(node, i)));
        putchar('\n');
    }
}

static void print_path(void)
{
    for (int i = 0; i < stack_size(); ++i)
        printf("%s%s", i ? " -> " : "", node_id(stack_node(i)));
    putchar('\n');
}

static void print_turn(void)
{
    int active = current_node();
    printf("\n%s (%s) | %d/%d unlocked | Score %d | Hints %d | %ds\n",
           node_id(active), node_name(active), unlocked_count(), NODE_COUNT,
           score(), hints_left(), elapsed_seconds(now()));
    printf("Stack (top on right): ");
    print_path();
    printf("Connected:");
    for (int i = 0; i < neighbor_count(active); ++i)
        printf(" %s", node_id(neighbor(active, i)));
    puts("\nEnter a node ID, MAP, BACK, ROUTE, RESTART, or QUIT.");
}

static void print_checkpoint(void)
{
    int node = target_node();
    printf("\nSecurity checkpoint %s | %s\n%s\n", node_id(node),
           question_topic(node), question_text(node));
    for (int i = 0; i < 4; ++i)
        printf("  %c. %s\n", 'A' + i, question_choice(node, i));
    if (*question_hint()) printf("Hint: %s\n", question_hint());
    printf("Choose A-D, HINT (%d left), or CANCEL.\n", hints_left());
}

static void print_challenge(void)
{
    puts("\nShortest-path challenge");
    puts("Which route from C13 to M01 uses fewer connections? Every link has equal cost.");
    for (int choice = 0; choice < 2; ++choice) {
        printf("  %c. ", 'A' + choice);
        for (int i = 0; i < route_length(choice); ++i)
            printf("%s%s", i ? " -> " : "", node_id(route_node(choice, i)));
        putchar('\n');
    }
    puts("Choose A, B, or CANCEL.");
}

int main(void)
{
    char input[80];
    reset_game(now());
    puts("CYBER ESCAPE | Find the Main Server");
    puts("Clear DSA checkpoints to travel from C13 to M01.");
    puts("The shortest-path challenge is required for main server access.");
    print_graph();

    for (;;) {
        switch (screen()) {
        case IDLE: print_turn(); break;
        case CHECKPOINT: print_checkpoint(); break;
        case ROUTE_CHALLENGE: print_challenge(); break;
        case VICTORY:
            printf("\nVictory! Main server reached in %d seconds. Final score: %d\n",
                   elapsed_seconds(now()), score());
            printf("Final path: ");
            print_path();
            puts("Enter RESTART or QUIT.");
            break;
        }

        printf("> ");
        fflush(stdout);
        if (!fgets(input, sizeof input, stdin)) break;
        size_t length = strcspn(input, "\r\n");
        if (input[length] == '\0' && !feof(stdin)) {
            int c;
            do { c = getchar(); } while (c != '\n' && c != EOF);
        }
        input[length] = '\0';
        for (size_t i = 0; i < length; ++i)
            if (input[i] >= 'a' && input[i] <= 'z') input[i] += 'A' - 'a';

        if (strcmp(input, "QUIT") == 0) break;
        if (strcmp(input, "RESTART") == 0) {
            reset_game(now());
        } else if (screen() == CHECKPOINT) {
            if (strcmp(input, "CANCEL") == 0) close_screen();
            else if (strcmp(input, "HINT") == 0) {
                if (!use_hint()) puts("You have no hints left.");
            } else if (length == 1 && input[0] >= 'A' && input[0] <= 'D') {
                if (answer_checkpoint(input[0] - 'A', now()) == WRONG)
                    puts("Access denied. Try again. (-15 points)");
            } else puts("Enter A-D, HINT, or CANCEL.");
        } else if (screen() == ROUTE_CHALLENGE) {
            if (strcmp(input, "CANCEL") == 0) close_screen();
            else if (length == 1 && input[0] >= 'A' && input[0] <= 'B') {
                if (answer_challenge(input[0] - 'A') == CHALLENGE_PASSED)
                    puts("Correct. BFS visits nodes one connection at a time.");
                else puts("Try again. Count the links between machines.");
            } else puts("Enter A, B, or CANCEL.");
        } else if (screen() == IDLE) {
            if (strcmp(input, "MAP") == 0) print_graph();
            else if (strcmp(input, "BACK") == 0) {
                if (!go_back()) puts("You are at the bottom of the stack.");
            } else if (strcmp(input, "ROUTE") == 0) open_challenge();
            else {
                int destination = -1;
                for (int i = 0; i < NODE_COUNT; ++i)
                    if (strcmp(input, node_id(i)) == 0) destination = i;
                int result = attempt_travel(destination);
                if (result == INVALID) puts("Choose a directly connected machine.");
                if (result == STACK_FULL) puts("The stack is full. Use BACK before traveling.");
            }
        }
    }
    return 0;
}
#endif
