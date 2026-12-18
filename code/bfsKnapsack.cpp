//  KNAPSACK 0/1 - BFS 
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <chrono>
using namespace std;
const string FOLDER = "data/";
const double TIME_LIMIT = 5.0; // seconds PER INSTANCE, after that: TIMEOUT
const long long MAX_STATES = 10000000;// memory limit: max number of states in the queue,
                                        // after that: MEMORY_LIMIT
const int MAX_CONSECUTIVE_FAILS = 1; // 1 = the first failure of a family skips the rest of that family
const int NB_RUNS = 1;  // 1 = each instance is run once (fastest) 
const int MAX_REPLICATE = 100; // 100 = all instances. Put 10 to use only 10 instances

// the two families whose effect is compared (names of the column "family")
const string FAMILY_A = "small_capacity";
const string FAMILY_B = "large_capacity";
const int MAX_N = 10000;

// ----- the instance -----
int n;
long long W;
long long v[MAX_N];       
long long w[MAX_N];                

// ----- the decision -----
long long bestValue;
int bestChoice[MAX_N]; // 1 = taken, 0 = not taken

// ----- statistics ----- 
long long nodes;   
long long maxQueue; 
bool timedOut;
bool memoryOut;

// ----- time -----
chrono::steady_clock::time_point startTime;

double secondsSinceStart()
{
    chrono::duration<double> d = chrono::steady_clock::now() - startTime;
    return d.count();
}

// ----- the queue of the BFS -----
struct State
{
    long long value;
    long long weight;
    int parent;
    int take;
};
vector<State> queueStates;

// ----- what runAlgorithm gives back -----
string resStatus;                  
long long resValue;
long long resTime;     
long long resNodes;
long long resQueue;
string resItems;    

//  the queue is read level by level:
//     level 0 = the root, level i = all the nodes after i decisions
//  (the child "do not take" and, if it fits, the child "take").
void bfs()
{
    long long counter = 0;

    // put the root in the queue
    queueStates.push_back(State{0, 0, -1, -1});
    nodes = 1;
    maxQueue = 1;

    size_t levelStart = 0;      // the current level is queueStates[levelStart..levelEnd - 1]
    size_t levelEnd = 1;

    for (int level = 0; level < n; level++)
    {
        size_t levelSize = levelEnd - levelStart;
        if ((long long)queueStates.size() + 2 * (long long)levelSize > MAX_STATES)
        {
            memoryOut = true;
            return;
        }
        queueStates.reserve(queueStates.size() + 2 * levelSize);
        // take out every node of the current level
        for (size_t k = levelStart; k < levelEnd; k++)
        {
            long long currentValue = queueStates[k].value;
            long long currentWeight = queueStates[k].weight;

            queueStates.push_back(State{currentValue, currentWeight, (int)k, 0});

            if (currentWeight + w[level] <= W)
            {
                queueStates.push_back(State{currentValue + v[level], currentWeight + w[level], (int)k, 1});
            }

            counter++;
            if (counter % 65536 == 0 && secondsSinceStart() > TIME_LIMIT)
            {
                timedOut = true;
                return;
            }
        }

        // the children we just added are the next level
        levelStart = levelEnd;
        levelEnd = queueStates.size();
        long long newLevelSize = (long long)(levelEnd - levelStart);
        nodes = nodes + newLevelSize;
        if (newLevelSize > maxQueue)
        {
            maxQueue = newLevelSize;
        }
    }
    size_t best = levelStart;
    for (size_t k = levelStart + 1; k < levelEnd; k++)
    {
        if (queueStates[k].value > queueStates[best].value)
        {
            best = k;
        }
    }
    bestValue = queueStates[best].value;

    // go back from the best leaf to the root to read the decisions
    int p = (int)best;
    for (int k = n - 1; k >= 0; k--)
    {
        bestChoice[k] = queueStates[p].take;
        p = queueStates[p].parent;
    }
}
//  runs the BFS

void runAlgorithm()
{
    resStatus = "OK";
    resValue = 0;
    resTime = 0;
    resNodes = 0;
    resQueue = 0;
    resItems = "";

    double totalSeconds = 0;
    int runsDone = 0;
    int runsWanted = NB_RUNS;

    for (int r = 0; r < runsWanted; r++)
    {
        // reset
        bestValue = 0;
        nodes = 0;
        maxQueue = 0;
        timedOut = false;
        memoryOut = false;
        vector<State>().swap(queueStates);   
        for (int k = 0; k < n; k++)
        {
            bestChoice[k] = 0;
        }

        startTime = chrono::steady_clock::now();
        bfs();
        double elapsed = secondsSinceStart();

        if (timedOut == true)
        {
            resStatus = "TIMEOUT";     
            vector<State>().swap(queueStates);
            return;
        }
        if (memoryOut == true)
        {
            resStatus = "MEMORY_LIMIT";   
            vector<State>().swap(queueStates);
            return;
        }

        totalSeconds = totalSeconds + elapsed;
        runsDone = runsDone + 1;
    }

    resValue = bestValue;
    resTime = (long long)(totalSeconds / runsDone * 1000000.0);
    resNodes = nodes;
    resQueue = maxQueue;
    for (int k = 0; k < n; k++)
    {
        if (bestChoice[k] == 1)
        {
            resItems = resItems + to_string(k + 1) + " ";
        }
    }
    vector<State>().swap(queueStates);
}

int main()
{
    ofstream out(FOLDER + "results_bfs.csv");
    if (!out)
    {
        std::cout << "Cannot create the output file in " << FOLDER << " -> check FOLDER" << std::endl;
        return 1;
    }
    out << "instance_id;family;n;capacity;"
        << "status_bfs;value_bfs;time_bfs_us;nodes_bfs;queue_bfs;items_bfs" << endl;

    // second file: averages for the two families
    ofstream outFam(FOLDER + "families_bfs.csv");
    if (!outFam)
    {
        std::cout << "Cannot create families_bfs.csv in " << FOLDER << " -> check FOLDER" << std::endl;
        return 1;
    }
    outFam << "n;family;nb_instances;"
           << "bfs_ok;bfs_timeouts;bfs_memory_limits;bfs_avg_time_us;bfs_avg_nodes;bfs_avg_queue" << endl;

    //files names
    string instFiles[] = {
        "knapsack_n0010/instances_n0010.csv",
        "knapsack_n0020/instances_n0020.csv",
        "knapsack_n0030/instances_n0030.csv",
        "knapsack_n0050/instances_n0050.csv",
        "knapsack_n0075/instances_n0075.csv",
        "knapsack_n0100/instances_n0100.csv",
        "knapsack_n0150/instances_n0150.csv",
        "knapsack_n0250/instances_n0250.csv",
        "knapsack_n0400/instances_n0400.csv",
        "knapsack_n0650/instances_n0650.csv",
        "knapsack_n1000/instances_n1000.csv",
        "knapsack_n1600/instances_n1600.csv",
        "knapsack_n2500/instances_n2500.csv",
        "knapsack_n4000/instances_n4000.csv",
        "knapsack_n10000/instances_n10000.csv"
    };
    string itemsFiles[] = {
        "knapsack_n0010/items_n0010.csv",
        "knapsack_n0020/items_n0020.csv",
        "knapsack_n0030/items_n0030.csv",
        "knapsack_n0050/items_n0050.csv",
        "knapsack_n0075/items_n0075.csv",
        "knapsack_n0100/items_n0100.csv",
        "knapsack_n0150/items_n0150.csv",
        "knapsack_n0250/items_n0250.csv",
        "knapsack_n0400/items_n0400.csv",
        "knapsack_n0650/items_n0650.csv",
        "knapsack_n1000/items_n1000.csv",
        "knapsack_n1600/items_n1600.csv",
        "knapsack_n2500/items_n2500.csv",
        "knapsack_n4000/items_n4000.csv",
        "knapsack_n10000/items_n10000.csv"
    };
    int nbFiles = 15;                // how many names are in each list

    for (int s = 0; s < nbFiles; s++)
    {
        string instFile = FOLDER + instFiles[s];
        string itemsFile = FOLDER + itemsFiles[s];
        ifstream fi(instFile);
        ifstream fit(itemsFile);
        if (!fi || !fit)
        {
            std::cout << "Cannot open " << instFile << " or " << itemsFile << std::endl;
            continue;
        }

        string line;
        getline(fi, line);      // skip the header line
        getline(fit, line);     // skip the header line

        string id, family, nText, repText, capText;
        int done = 0;

        // for the rule consecutive failures
        int consecutiveFails = 0;
        bool skipRest = false;
        string lastFamily = "";

        // sums for the 2 families (index 0 = FAMILY_A, index 1 = FAMILY_B)
        int famCount[2] = {0, 0};
        int famOk[2] = {0, 0};
        int famTimeout[2] = {0, 0};
        int famMemory[2] = {0, 0};
        long long famTime[2] = {0, 0};
        long long famNodes[2] = {0, 0};
        long long famQueue[2] = {0, 0};

        while (getline(fi, id, ','))
        {
            // instances file: instance_id, family, n, replicate, capacity
            getline(fi, family, ',');
            getline(fi, nText, ',');
            getline(fi, repText, ',');
            getline(fi, capText);
            n = stoi(nText);
            W = stoll(capText);
            int replicate = stoi(repText);

            // items file: instance_id, item_index, weight, profit
            for (int i = 0; i < n; i++)
            {
                string itemId, indexText, weightText, profitText;
                getline(fit, itemId, ',');
                getline(fit, indexText, ',');
                getline(fit, weightText, ',');
                getline(fit, profitText);
                w[i] = stoll(weightText);
                v[i] = stoll(profitText);
            }

            // skip the instances we do not want to run
            if (replicate > MAX_REPLICATE)
            {
                continue;
            }

            // new family: start counting again
            if (family != lastFamily)
            {
                consecutiveFails = 0;
                skipRest = false;
            }
            lastFamily = family;

            // rule consecutive failures is skip the rest of the family
            if (skipRest == true)
            {
                continue;
            }

            // the BFS 
            runAlgorithm();
            string status = resStatus;
            long long value = resValue;
            long long timeUs = resTime;
            long long nodesBfs = resNodes;
            long long queueBfs = resQueue;
            string items = resItems;

            //one row in the CSV 
            out << id << ";" << family << ";" << n << ";" << W << ";";
            out << status << ";";
            if (status == "OK")
            {
                out << value << ";" << timeUs << ";" << nodesBfs << ";" << queueBfs << ";" << items;
            }
            else
            {
                out << ";;;;";           // empty cells so nothing is invented
            }
            out << endl;

            //add this instance to the family sums 
            int f = -1;
            if (family == FAMILY_A)
            {
                f = 0;
            }
            else if (family == FAMILY_B)
            {
                f = 1;
            }
            if (f != -1)
            {
                famCount[f] = famCount[f] + 1;
                if (status == "OK")
                {
                    famOk[f] = famOk[f] + 1;
                    famTime[f] = famTime[f] + timeUs;
                    famNodes[f] = famNodes[f] + nodesBfs;
                    famQueue[f] = famQueue[f] + queueBfs;
                }
                else if (status == "TIMEOUT")
                {
                    famTimeout[f] = famTimeout[f] + 1;
                }
                else if (status == "MEMORY_LIMIT")
                {
                    famMemory[f] = famMemory[f] + 1;
                }
            }

            //rule: consecutive failures (TIMEOUT or MEMORY_LIMIT) 
            if (status == "TIMEOUT" || status == "MEMORY_LIMIT")
            {
                consecutiveFails = consecutiveFails + 1;
            }
            else
            {
                consecutiveFails = 0;
            }
            if (consecutiveFails >= MAX_CONSECUTIVE_FAILS)
            {
                skipRest = true;
                std::cout << "n = " << n << ": " << consecutiveFails
                          << " failure(s) in a row -> skipping the rest of the family " << family << std::endl;
            }

            done = done + 1;
        }

        //write the 2 family rows of this size in families_bfs.csv 
        if (done > 0)
        {
            for (int f = 0; f < 2; f++)
            {
                string famName = FAMILY_A;
                if (f == 1)
                {
                    famName = FAMILY_B;
                }
                outFam << n << ";" << famName << ";" << famCount[f] << ";";
                outFam << famOk[f] << ";" << famTimeout[f] << ";" << famMemory[f] << ";";
                if (famOk[f] > 0)
                {
                    outFam << (famTime[f] / famOk[f]) << ";" << (famNodes[f] / famOk[f]) << ";"
                           << (famQueue[f] / famOk[f]) << endl;
                }
                else
                {
                    outFam << ";;" << endl;         // nothing solved so empty cells
                }
            }
        }

        std::cout << instFile << " done (" << done << " instances)" << std::endl;
        fi.close();
        fit.close();
    }

    out.close();
    outFam.close();
    std::cout << "Finished. See results_bfs.csv and families_bfs.csv" << std::endl;
    return 0;
}