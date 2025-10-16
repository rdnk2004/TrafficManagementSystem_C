#include <stdio.h>      // For input/output functions like printf, scanf
#include <string.h>     // For string operations like strncpy, strcpy
#include <stdlib.h>     // For memory allocation like malloc, free
#include <time.h>       // For time-based random seeding with srand(time(NULL))
#include <unistd.h>     // For sleep() delay on Unix-like systems (Linux/Mac)
// Note: For Windows, replace with #include <windows.h> and use Sleep(milliseconds)


// Constants: These define fixed values to make code easy to modify without changing everywhere
#define MAX_QUEUE_SIZE 100        // Max vehicles per direction's queue (efficient: fixed-size array)
#define MAX_ID_LEN 10             // Max chars for vehicle ID (e.g., "KA01*" for emergency)
#define NUM_DIRECTIONS 4          // Fixed 4-way junction: North, East, South, West
#define VEHICLES_PER_GREEN 2      // Vehicles allowed to pass per green light (simple limit)
#define GREEN_TIME 2              // Green light duration in seconds (realistic pause)
#define ADD_RANDOM_CHANCE 30      // % chance to add random vehicle after each cycle (1/3 approx.)
#define EMERGENCY_CHANCE 10       // % chance for random vehicle to be emergency
#define AUTO_INITIAL_VEHICLES 8   // Number of random vehicles to auto-add if none manual


// ANSI color codes: Simple escape sequences for colored console output (works on most terminals)
#define ANSI_GREEN "\x1b[32m"     // Green text for "green light" status
#define ANSI_RED   "\x1b[31m"     // Red for errors (unused here, but ready)
#define ANSI_YELLOW "\x1b[33m"    // Yellow for random arrivals/warnings
#define ANSI_RESET "\x1b[0m"      // Reset to normal text color


// Circular Queue Structure: Efficient array-based implementation for FIFO with wrap-around
// Wrap-around uses modulo (%) to reuse array space, avoiding shifts (O(1) ops)
typedef struct {
    char vehicles[MAX_QUEUE_SIZE][MAX_ID_LEN];  // 2D array: rows for vehicles, cols for ID chars
    int isEmergency[MAX_QUEUE_SIZE];            // Parallel array: 1=emergency (priority flag), 0=normal
    int front;                                  // Index of next vehicle to dequeue (remove)
    int rear;                                   // Index where next enqueue (add) goes
    int size;                                   // Current count of vehicles (for empty/full checks)
    int capacity;                               // Max size (fixed for simplicity/efficiency)
} CircularQueue;


// Global Variables: Shared across functions (simple for beginner; avoids passing everywhere)
// Note: In larger code, pass as params, but here keeps it concise
CircularQueue queues[NUM_DIRECTIONS];         // Array of 4 queues (one per direction)
FILE *logFile = NULL;                         // File pointer for logging (opened once)
int currentDirection = 0;                     // Tracks active green direction (0=North, etc.)

// Direction names: String array for easy printing (avoids hardcoding strings)
const char *directions[NUM_DIRECTIONS] = {"North", "East", "South", "West"};


// Function Declarations: Forward prototypes for functions used before their definition
// (Simple organization: init first, then ops, then helpers)
void initQueue(CircularQueue *q, int capacity);  // Setup a queue to empty state
int isEmpty(CircularQueue *q);                   // Check if no vehicles
int isFull(CircularQueue *q);                    // Check if at max capacity
void enqueue(CircularQueue *q, const char *vehicleID, int emergency);  // Add to rear
char* dequeue(CircularQueue *q, int *isEmer);    // Remove from front, set emergency flag
void displayQueue(CircularQueue *q, const char *direction);  // Print queue contents
void generateRandomVehicleID(char *id);          // Create fake ID like "KA12345"
void addRandomVehicle(int dir);                  // Enqueue random vehicle + log/print
void logMovement(const char *direction, const char *vehicleID, const char *action);  // Write to file


// Main Function: Entry point - initializes, adds initials, runs simulation loop
int main() {
    int i;  // Loop variable (simple int for counters)

    // Step 1: Initialize all 4 queues to empty (O(1) per queue)
    for (i = 0; i < NUM_DIRECTIONS; i++) {
        initQueue(&queues[i], MAX_QUEUE_SIZE);  // & for pointer to array element
    }

    // Step 2: Seed random generator once (uses current time for variety)
    srand(time(NULL));  // time(NULL) = current seconds since 1970

    // Step 3: Open log file in append mode ("a") to add new logs without overwriting old ones
    logFile = fopen("traffic_log.txt", "a");  // "a" = append; creates if missing
    if (logFile == NULL) {
        printf(ANSI_RED "Warning: Cannot open log file! Logging disabled." ANSI_RESET "\n");
    } else {
        // Write header to log only if it's a new run (simple: always append a separator)
        // Fix: Use local var for time() to avoid & on temporary
        time_t startTime = time(NULL);
        fprintf(logFile, "\n--- New Traffic Simulation Log ---\n");
        fprintf(logFile, "Started: %s\n\n", ctime(&startTime));  // ctime adds newline
    }

    // Step 4: Print header (matches sample; fixed 4 directions)
    printf("--- Traffic Signal Simulation (Enhanced) ---\n");
    printf("Directions: %s, %s, %s, %s\n\n", 
           directions[0], directions[1], directions[2], directions[3]);

    // Step 5: User adds initial vehicles interactively (loop until 'n')
    char addChoice;  // Single char for y/n input
    printf("Add initial vehicles? (y/n): ");
    scanf(" %c", &addChoice);  // Space skips whitespace (e.g., enter key)
    while (addChoice == 'y' || addChoice == 'Y') {
        int dirIndex, emergency;  // Local vars for input
        char vehicleID[MAX_ID_LEN];  // Buffer for ID string

        // Input direction (validate for efficiency - avoid crashes)
        printf("Direction (0=%s, 1=%s, 2=%s, 3=%s): ", 
               directions[0], directions[1], directions[2], directions[3]);
        scanf("%d", &dirIndex);
        if (dirIndex < 0 || dirIndex >= NUM_DIRECTIONS) {
            printf(ANSI_RED "Invalid! Use 0-3." ANSI_RESET "\n");
            goto next_add;  // Simple jump to retry (beginner-friendly; avoid nested if)
        }

        // Input ID and emergency flag
        printf("Vehicle ID (e.g., KA01): ");
        scanf("%s", vehicleID);  // %s reads until space (safe for short IDs)
        printf("Emergency? (1=Yes, 0=No): ");
        scanf("%d", &emergency);

        // Add to queue and log (enqueue handles full check)
        enqueue(&queues[dirIndex], vehicleID, emergency);
        logMovement(directions[dirIndex], vehicleID, "ARRIVED");

        next_add:  // Label for retry loop
        printf("Add another? (y/n): ");
        scanf(" %c", &addChoice);
    }
    printf("\n");  // Clean spacing

    // New Feature: If no manual vehicles added, auto-generate random ones for simulation
    int totalVehicles = 0;
    for (i = 0; i < NUM_DIRECTIONS; i++) {
        totalVehicles += queues[i].size;  // Sum sizes (O(1) per queue)
    }
    if (totalVehicles == 0) {
        printf(ANSI_YELLOW "No initial vehicles added. Generating %d random ones...\n" ANSI_RESET, AUTO_INITIAL_VEHICLES);
        for (i = 0; i < AUTO_INITIAL_VEHICLES; i++) {
            int randDir = rand() % NUM_DIRECTIONS;  // Random direction
            addRandomVehicle(randDir);  // Uses existing func (enqueue + log + print)
        }
        printf("\n");  // Spacing after autos
    }

    // Step 6: Display initial state (loop over directions)
    printf("Initial Queues:\n");
    for (i = 0; i < NUM_DIRECTIONS; i++) {
        displayQueue(&queues[i], directions[i]);  // Prints label + contents
    }
    printf("\n");

    // Step 7: Simulation Loop - runs until user says 'n' (do-while for at least one cycle)
    char choice;
    do {
        // Announce green (color for visual cue)
        printf(ANSI_GREEN "GREEN for %s" ANSI_RESET "\n", directions[currentDirection]);

        // Simulate timing: Pause for GREEN_TIME (realistic, non-blocking)
        printf("Green active %d sec...\n", GREEN_TIME);
        sleep(GREEN_TIME);  // sleep(1) = 1 sec; efficient for sim, not production

        // Process vehicles if any (empty check first - O(1))
        if (isEmpty(&queues[currentDirection])) {
            printf(ANSI_YELLOW "No vehicles." ANSI_RESET "\n");
            logMovement(directions[currentDirection], "NONE", "WAITING");
        } else {
            // Dequeue loop: Up to VEHICLES_PER_GREEN (simple while, O(1) per op)
            printf("Passed: ");
            int passed = 0;  // Counter
            while (passed < VEHICLES_PER_GREEN && !isEmpty(&queues[currentDirection])) {
                int isEmer;  // Flag for emergency
                char *passedID = dequeue(&queues[currentDirection], &isEmer);
                if (passedID) {  // Safe check (though !empty ensures)
                    printf("%s", passedID);
                    if (isEmer) printf("*");  // Visual mark
                    // Log action (emergency gets special note)
                    const char *action = isEmer ? "PASSED (EMER)" : "PASSED";
                    logMovement(directions[currentDirection], passedID, action);
                    // Comma if more coming (avoids trailing comma)
                    if (passed < VEHICLES_PER_GREEN - 1 && !isEmpty(&queues[currentDirection])) {
                        printf(", ");
                    }
                    free(passedID);  // Clean up memory (prevents leaks)
                    passed++;
                }
            }
            printf("\n");

            // Show remaining (reuse display func)
            printf("Remaining in %s: ", directions[currentDirection]);
            displayQueue(&queues[currentDirection], NULL);  // No label
        }

        // Enhancement: Random arrival? (efficient rand() call)
        if (rand() % 100 < ADD_RANDOM_CHANCE) {  // %100 for 0-99, <30 = ~30%
            int randDir = rand() % NUM_DIRECTIONS;  // Random 0-3
            addRandomVehicle(randDir);  // Handles enqueue/log/print
        }

        // Cycle to next (modulo for wrap: 3+1=0)
        currentDirection = (currentDirection + 1) % NUM_DIRECTIONS;
        printf("Next: %s\n", directions[currentDirection]);

        // User control: Continue?
        printf("\nContinue? (y/n): ");
        scanf(" %c", &choice);
        printf("\n");

    } while (choice == 'y' || choice == 'Y');

    // Cleanup: Close file if open
    if (logFile != NULL) {
        // Fix: Use local var for time() to avoid & on temporary
        time_t endTime = time(NULL);
        fprintf(logFile, "--- Ended: %s---\n", ctime(&endTime));
        fclose(logFile);
        printf("Log appended to traffic_log.txt\n");
    }

    printf("--- End Simulation ---\n");
    return 0;  // Success exit
}


// initQueue: Reset queue pointers and counters (O(1) - no loops)
void initQueue(CircularQueue *q, int capacity) {
    q->front = 0;      // Start at beginning
    q->rear = -1;      // No items yet (enqueue will ++ to 0)
    q->size = 0;       // Empty count
    q->capacity = capacity;  // Set max
    // Note: Arrays auto-zero in struct, but for safety, could loop memset if needed
}


// isEmpty: Quick size check (O(1), no traversal)
int isEmpty(CircularQueue *q) {
    return q->size == 0;
}


// isFull: Quick size check (O(1))
int isFull(CircularQueue *q) {
    return q->size == q->capacity;
}


// enqueue: Add to rear with wrap (O(1)); handles full gracefully
void enqueue(CircularQueue *q, const char *vehicleID, int emergency) {
    if (isFull(q)) {
        printf(ANSI_RED "Full queue! Skipped %s" ANSI_RESET "\n", vehicleID);
        return;  // Early exit - efficient
    }
    // Wrap rear (modulo handles end-of-array)
    q->rear = (q->rear + 1) % q->capacity;
    // Copy ID safely (strncpy prevents overflow)
    strncpy(q->vehicles[q->rear], vehicleID, MAX_ID_LEN - 1);
    q->vehicles[q->rear][MAX_ID_LEN - 1] = '\0';  // Null-terminate
    q->isEmergency[q->rear] = emergency ? 1 : 0;  // Set flag (simple ternary)
    q->size++;  // Increment count
}


// dequeue: Remove from front with wrap (O(1)); sets emergency out-param
char* dequeue(CircularQueue *q, int *isEmer) {
    if (isEmpty(q)) {
        *isEmer = 0;
        return NULL;  // Safe null
    }
    // Check front for emergency (simple array access)
    int actualFront = q->front;
    *isEmer = q->isEmergency[actualFront] ? 1 : 0;
    // Allocate and copy ID (malloc for return; caller frees)
    char *dequeuedID = (char*)malloc(MAX_ID_LEN * sizeof(char));
    if (dequeuedID) {  // Malloc safety (rare fail)
        strncpy(dequeuedID, q->vehicles[actualFront], MAX_ID_LEN);
        dequeuedID[MAX_ID_LEN - 1] = '\0';  // Safe terminate
    }
    // Update front (wrap)
    q->front = (q->front + 1) % q->capacity;
    q->size--;  // Decrement
    return dequeuedID;
}


// displayQueue: Print from front to rear with wrap (O(n) where n=size, efficient for small n)
void displayQueue(CircularQueue *q, const char *direction) {
    if (direction) printf("%s: ", direction);  // Optional label
    if (isEmpty(q)) {
        printf("[ ]\n");  // Empty symbol
        return;
    }
    printf("[");  // Start bracket
    int i = q->front;    // Traverse from front
    int count = 0;       // To stop at size
    while (count < q->size) {
        printf("%s", q->vehicles[i]);  // Print ID
        if (q->isEmergency[i]) printf("*");  // Emergency mark
        count++;
        if (count < q->size) printf(", ");  // Comma separator
        i = (i + 1) % q->capacity;  // Wrap index
    }
    printf("]\n");  // End bracket
}


// generateRandomVehicleID: Simple random ID generator (O(1); uses rand/sprintf)
void generateRandomVehicleID(char *id) {
    // Prefix array: Cycle through common ones
    const char *prefixes[] = {"KA", "KL", "TN", "MH"};
    int prefixIdx = rand() % 4;  // 0-3
    int num1 = rand() % 100;     // 00-99
    int num2 = rand() % 1000;    // 000-999
    // Format: Prefix + 2dig + 3dig (fits MAX_ID_LEN)
    sprintf(id, "%s%02d%03d", prefixes[prefixIdx], num1, num2);
}


// addRandomVehicle: Wrapper for random enqueue (calls generate + enqueue + print/log)
void addRandomVehicle(int dir) {
    char randID[MAX_ID_LEN];
    generateRandomVehicleID(randID);  // Get ID
    int isEmer = (rand() % 100 < EMERGENCY_CHANCE) ? 1 : 0;  // Chance calc
    enqueue(&queues[dir], randID, isEmer);  // Add (global queues)
    // Print with color/mark
    printf(ANSI_YELLOW "Random: %s%s to %s" ANSI_RESET "%s\n", 
           randID, isEmer ? "*" : "", directions[dir], isEmer ? " (EMER!)" : "");
    // Log
    const char *action = isEmer ? "RANDOM (EMER)" : "RANDOM";
    logMovement(directions[dir], randID, action);
}


// logMovement: Append to file (O(1) amortized; buffered I/O efficient)
void logMovement(const char *direction, const char *vehicleID, const char *action) {
    if (logFile == NULL) return;  // Early exit if failed
    // Fix: Use local var for time() to avoid & on temporary
    time_t now = time(NULL);
    // fprintf with ctime (includes time)
    fprintf(logFile, "[%s] %s | %s | %s\n", ctime(&now), direction, vehicleID, action);
    fflush(logFile);  // Optional: Flush for immediate write (safe but minor perf hit)
}
