#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
using namespace std;

const string FOLDER = "";           
const string DATA = "data/";       

const double TIME_LIMIT = 5.0;      // seconds PER INSTANCE, after that: TIMEOUT
const int MAX_CONSECUTIVE_FAILS = 1;      // the first TIMEOUT of a family skips the rest of that family
const int NB_RUNS = 1;              //  instance is run once (fastest)
const int MAX_REPLICATE = 100;      // all instances used
// The two families whose effect is compared in dfs
const string FAMILY_A = "small_capacity";
const string FAMILY_B = "large_capacity";
const int MAX_N = 10000;


int n;
long long W;
long long v[MAX_N];                 // values 
long long w[MAX_N];                 // weights

long long bestValue;
int bestChoice[MAX_N];              // 1 = taken, 0 = not taken used for the best solution found
int choice[MAX_N];                  // current path used for the current solution being explored


long long nodes;                    // number of nodes visited
int maxDepth;                       // recursive max depth and in iterative max stack size
bool timedOut;

// ----- Time -----
chrono::steady_clock::time_point startTime;

double secondsSinceStart()
{
    chrono::duration<double> d = chrono::steady_clock::now() - startTime;
    return d.count();
}

// ----- Stack for the iterative DFS -----
// i used 4 arrays instead of a struct to avoid the problem of the compiler complaining about a struct with 4 long long members being too big for the stack
//but it act exactly like a stack of structs with 4 members: level, value, weight and take
//pop is done by decreasing top, push is done by increasing top and writing to the arrays at index top
int stLevel[MAX_N + 5];
long long stValue[MAX_N + 5];
long long stWeight[MAX_N + 5];
int stTake[MAX_N + 5];

// ----- What runAlgorithm gives back it used for writing the CSV files -----
string resStatus;                   // OK, TIMEOUT or SKIPPED
long long resValue;
long long resTime;                  // average time in microseconds
long long resNodes;
int resDepth;
string resItems;                  

void saveBest(long long value)
{
    bestValue = value;
    for (int k = 0; k < n; k++)
    {
        bestChoice[k] = choice[k];
    }
}


//  RECURSIVE DFS
void dfsRecursive(int i, long long currentValue, long long currentWeight)
{
    if (timedOut == true)
    {
        return;
    }

    nodes++;
    if (nodes % 1000000 == 0 && secondsSinceStart() > TIME_LIMIT)
    {
        timedOut = true;
    }
    if (i > maxDepth)
    {
        maxDepth = i;
    }

    // Base case: all items are decided
    if (i == n)
    {
        if (currentValue > bestValue)
        {
            saveBest(currentValue);
        }
        return;
    }

    //  TAKE item i (only if it fits)
    if (currentWeight + w[i] <= W)
    {
        choice[i] = 1;
        dfsRecursive(i + 1, currentValue + v[i], currentWeight + w[i]);
    }

    //  DO NOT TAKE item i
    choice[i] = 0;
    dfsRecursive(i + 1, currentValue, currentWeight);
}

//  ITERATIVE DFS 
//  One element of the stack = one node of the tree:
//     level = number of items already decided
//     value, weight = what is in the bag at this node
//     take = decision that led to this node (1, 0, or -1 for the root)
// ============================================================
void dfsIterative()
{
    int top = 0;        // number of elements in the stack
    // push the root node
    stLevel[top] = 0;
    stValue[top] = 0;
    stWeight[top] = 0;
    stTake[top] = -1;
    top = top + 1;

    while (top > 0 && timedOut == false)
    {
        // Pop one node
        top = top - 1;
        int level = stLevel[top];
        long long currentValue = stValue[top];
        long long currentWeight = stWeight[top];
        int take = stTake[top];
         //save the decision that led to this node (1 = take, 0 = do not take, -1 = root)
        if (take != -1)
        {
            choice[level - 1] = take;
        }

        nodes++;
        if (nodes % 1000000 == 0 && secondsSinceStart() > TIME_LIMIT)
        {
            timedOut = true;
        }

        if (level == n)
        {
            // Base case: all items are decided
            if (currentValue > bestValue)
            {
                saveBest(currentValue);
            }
        }
        else
        {
            // Push do not take first 
            stLevel[top] = level + 1;
            stValue[top] = currentValue;
            stWeight[top] = currentWeight;
            stTake[top] = 0;
            top = top + 1;

            // Push take second 
            if (currentWeight + w[level] <= W)
            {
                stLevel[top] = level + 1;
                stValue[top] = currentValue + v[level];
                stWeight[top] = currentWeight + w[level];
                stTake[top] = 1;
                top = top + 1;
            }

            if (top > maxDepth)
            {
                maxDepth = top;
            }
        }
    }
}


void runAlgorithm(int type)
{
    resStatus = "OK";
    resValue = 0;
    resTime = 0;
    resNodes = 0;
    resDepth = 0;
    resItems = "";

    if (type == 1 && n > 5000)
    {
        resStatus = "SKIPPED";
        return;
    }

    double totalSeconds = 0;
    int runsDone = 0;
    int runsWanted = NB_RUNS;

    for (int r = 0; r < runsWanted; r++)
    {
     
        bestValue = 0;
        nodes = 0;
        maxDepth = 0;
        timedOut = false;
        for (int k = 0; k < n; k++)
        {
            choice[k] = 0;
            bestChoice[k] = 0;
        }

        startTime = chrono::steady_clock::now();
        if (type == 1)
        {
            dfsRecursive(0, 0, 0);
        }
        else
        {
            dfsIterative();
        }
        double elapsed = secondsSinceStart();
        
        if (timedOut == true)
        {
            resStatus = "TIMEOUT";      
            return;
        }

        totalSeconds = totalSeconds + elapsed;
        runsDone = runsDone + 1;
    }

    resValue = bestValue;
    resTime = (long long)(totalSeconds / runsDone * 1000000.0);
    resNodes = nodes;
    resDepth = maxDepth;
    for (int k = 0; k < n; k++)
    {
        if (bestChoice[k] == 1)
        {
            resItems = resItems + to_string(k + 1) + " ";
        }
    }
}

int main()
{
    ofstream out(FOLDER + "results_dfs.csv");
    if (!out)
    {
        std::cout << "Cannot create the output file in " << FOLDER << " -> check FOLDER" << std::endl;
        return 1;
    }
    out << "instance_id;family;n;capacity;"
        << "status_rec;value_rec;time_rec_us;nodes_rec;depth_rec;items_rec;"
        << "status_iter;value_iter;time_iter_us;nodes_iter;stack_iter;items_iter;"
        << "same_value;same_items" << endl;

    // second file: averages for the two families
    ofstream outFam(FOLDER + "families_dfs.csv");
    if (!outFam)
    {
        std::cout << "Cannot create families_dfs.csv in " << FOLDER << " -> check FOLDER" << std::endl;
        return 1;
    }
    outFam << "n;family;nb_instances;"
           << "rec_ok;rec_timeouts;rec_avg_time_us;rec_avg_nodes;"
           << "iter_ok;iter_timeouts;iter_avg_time_us;iter_avg_nodes" << endl;

   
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
    int nbFiles =  15;                // how many names are in each list

    for (int s = 0; s < nbFiles; s++)
    {
        string instFile = DATA + instFiles[s];
        string itemsFile = DATA + itemsFiles[s];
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

        // for the rule "consecutive failures"
        int consecutiveFails = 0;
        bool skipRest = false;
        string lastFamily = "";

        // sums for the 2 families (index 0 = FAMILY_A, index 1 = FAMILY_B)
        int famCount[2] = {0, 0};
        int famRecOk[2] = {0, 0};
        int famRecTimeout[2] = {0, 0};
        long long famRecTime[2] = {0, 0};
        long long famRecNodes[2] = {0, 0};
        int famIterOk[2] = {0, 0};
        int famIterTimeout[2] = {0, 0};
        long long famIterTime[2] = {0, 0};
        long long famIterNodes[2] = {0, 0};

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

            // new family start counting again
            if (family != lastFamily)
            {
                consecutiveFails = 0;
                skipRest = false;
            }
            lastFamily = family;

            // consecutive failures skip the rest of the size (or family)
            if (skipRest == true)
            {
                continue;
            }

            // ---- recursive ----
            runAlgorithm(1);
            string statusRec = resStatus;
            long long valueRec = resValue;
            long long timeRec = resTime;
            long long nodesRec = resNodes;
            int depthRec = resDepth;
            string itemsRec = resItems;

            // ---- iterative ----
            runAlgorithm(2);
            string statusIter = resStatus;
            long long valueIter = resValue;
            long long timeIter = resTime;
            long long nodesIter = resNodes;
            int depthIter = resDepth;
            string itemsIter = resItems;

            // ---- one row in the CSV ----
            out << id << ";" << family << ";" << n << ";" << W << ";";

            out << statusRec << ";";
            if (statusRec == "OK")
            {
                out << valueRec << ";" << timeRec << ";" << nodesRec << ";" << depthRec << ";" << itemsRec << ";";
            }
            else
            {
                out << ";;;;;";         // empty cells: nothing is invented
            }

            out << statusIter << ";";
            if (statusIter == "OK")
            {
                out << valueIter << ";" << timeIter << ";" << nodesIter << ";" << depthIter << ";" << itemsIter << ";";
            }
            else
            {
                out << ";;;;;";
            }

            // ---- are the two solutions the same? ----
            if (statusRec == "OK" && statusIter == "OK")
            {
                if (valueRec == valueIter)
                {
                    out << "YES;";
                }
                else
                {
                    out << "NO;";
                }
                if (itemsRec == itemsIter)
                {
                    out << "YES";
                }
                else
                {
                    out << "NO";
                }
            }
            else
            {
                out << ";";
            }
            out << endl;

            // ---- add this instance to the family sums ----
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
                if (statusRec == "OK")
                {
                    famRecOk[f] = famRecOk[f] + 1;
                    famRecTime[f] = famRecTime[f] + timeRec;
                    famRecNodes[f] = famRecNodes[f] + nodesRec;
                }
                else if (statusRec == "TIMEOUT")
                {
                    famRecTimeout[f] = famRecTimeout[f] + 1;
                }
                if (statusIter == "OK")
                {
                    famIterOk[f] = famIterOk[f] + 1;
                    famIterTime[f] = famIterTime[f] + timeIter;
                    famIterNodes[f] = famIterNodes[f] + nodesIter;
                }
                else if (statusIter == "TIMEOUT")
                {
                    famIterTimeout[f] = famIterTimeout[f] + 1;
                }
            }

            // ---- rule: consecutive failures (an instance fails if a DFS ended in TIMEOUT) ----
            if (statusRec == "TIMEOUT" || statusIter == "TIMEOUT")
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

        // ---- write the family averages to the second CSV ----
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

                outFam << famRecOk[f] << ";" << famRecTimeout[f] << ";";
                if (famRecOk[f] > 0)
                {
                    outFam << (famRecTime[f] / famRecOk[f]) << ";" << (famRecNodes[f] / famRecOk[f]) << ";";
                }
                else
                {
                    outFam << ";;";         // nothing solved: empty cells
                }

                outFam << famIterOk[f] << ";" << famIterTimeout[f] << ";";
                if (famIterOk[f] > 0)
                {
                    outFam << (famIterTime[f] / famIterOk[f]) << ";" << (famIterNodes[f] / famIterOk[f]) << endl;
                }
                else
                {
                    outFam << ";" << endl;
                }
            }
        }

        std::cout << instFile << " done (" << done << " instances)" << std::endl;
        fi.close();
        fit.close();
    }

    out.close();
    outFam.close();
    std::cout << "Finished. See results_dfs.csv and families_dfs.csv" << std::endl;
    return 0;
}