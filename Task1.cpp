#include <iostream>
#include <sstream>
#include <vector>
#include <unistd.h>
#include <sys/wait.h>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>

using namespace std;
extern char **environ;

// Split input line into separate arguments
vector<string> split(string line) {
    vector<string> args;
    string word;
    stringstream ss(line);
    while (ss >> word)
        args.push_back(word);
    return args;
}


// External Program Execution (fork + exec) + background execution
void execute(vector<string> args, bool background) {
    vector<char*> cargs;
    for (int i = 0; i < args.size(); i++)
    cargs.push_back(const_cast<char*>(args[i].c_str()));
    cargs.push_back(NULL);

    pid_t pid = fork();

    if (pid == 0) { // child process
        execvp(cargs[0], cargs.data());
        perror("exec");
        exit(1);
    }
    else if (!background) { 
        waitpid(pid, NULL, 0);
    }
}


// Process a single command line (parsing, redirection, background, built-ins)
void process(string line) {

    vector<string> args = split(line);
    if (args.empty()) return;

    bool background = false;
    string inputFile = "", outputFile = "";
    bool append = false;

 
    // Background execution check (&)
    if (args.back() == "&") {
        background = true;
        args.pop_back();
    }


    // Input/Output Redirection (Handles <  >  >>)
    for (int i = 0; i < args.size(); i++) {
        if (args[i] == "<") {
            inputFile = args[i+1];
            args.erase(args.begin()+i, args.begin()+i+2);
            i--;
        }
        else if (args[i] == ">") {
            outputFile = args[i+1];
            append = false;
            args.erase(args.begin()+i, args.begin()+i+2);
            i--;
        }
        else if (args[i] == ">>") {
            outputFile = args[i+1];
            append = true;
            args.erase(args.begin()+i, args.begin()+i+2);
            i--;
        }
    }


    // Save original stdin and stdout
    int save_in = dup(0);
    int save_out = dup(1);


    // Apply Input and output Redirection
    if (inputFile != "") {
        int fd = open(inputFile.c_str(), O_RDONLY);
        dup2(fd, 0);
        close(fd);
    }

    if (outputFile != "") {
        int fd;
        if (append)
            fd = open(outputFile.c_str(), O_WRONLY|O_CREAT|O_APPEND, 0644);
        else
            fd = open(outputFile.c_str(), O_WRONLY|O_CREAT|O_TRUNC, 0644);
        dup2(fd, 1);
        close(fd);
    }

    string cmd = args[0];



    // Built-in Commands

    // cd Command (change directory)
    if (cmd == "cd") {

        char cwd[1024];

        if (args.size() == 1) {
            if (getcwd(cwd, sizeof(cwd)) != NULL)
                cout << cwd << endl;
            else
                perror("getcwd");
        }
        else {
            if (chdir(args[1].c_str()) != 0) {
                cout.flush();          
                perror("cd");
            }
            else {
                if (getcwd(cwd, sizeof(cwd)) != NULL)
                    setenv("PWD", cwd, 1);
            }
        }
    }


    // dir Command (list directory content)
    else if (cmd == "dir") {
        string path = (args.size() > 1) ? args[1] : ".";
        DIR *d = opendir(path.c_str());
        if (d) {
            dirent *e;
            while ((e = readdir(d)) != NULL)
                cout << e->d_name << endl;
            closedir(d);
        }
    }


    // environ Command (print env variables)
    else if (cmd == "environ") {
        for (int i = 0; environ[i] != NULL; i++)
            cout << environ[i] << endl;
    }


    // set Command (create environment variable)
    else if (cmd == "set") {
        if (args.size() >= 3)
            setenv(args[1].c_str(), args[2].c_str(), 1);
    }


    // echo Command (like print)
    else if (cmd == "echo") {
        for (int i = 1; i < args.size(); i++)
            cout << args[i] << " ";
        cout << endl;
    }


    // help Command
    else if (cmd == "help") {

        int pipefd[2];
        pipe(pipefd);

        pid_t pid = fork();

        if (pid == 0) {
            dup2(pipefd[0], 0);
            close(pipefd[1]);
            close(pipefd[0]);
            execlp("more", "more", NULL);
            exit(1);
        } 
        else {
            close(pipefd[0]);

            string helpText =
                "MyShell Help:- \n"
                "cd             : Change directory\n"
                "dir            : List directory contents\n"
                "environ        : List environment variables\n"
                "set VAR VALUE  : Set environment variable\n"
                "echo           : Display text\n"
                "pause          : Wait for Enter key\n"
                "quit           : Exit shell\n"
                "Supports < > >> and & for background execution\n";

            write(pipefd[1], helpText.c_str(), helpText.size());
            close(pipefd[1]);
            waitpid(pid, NULL, 0);
        }
    }


    // pause Command (wait for enter input)
    else if (cmd == "pause") {
        cout << "Press Enter...";
        cin.ignore();
    }


    // quit Command
    else if (cmd == "quit") {
        exit(0);
    }


    // If not built-in function, execute as external program
    else {
        execute(args, background);
    }

    // Restore original stdin and stdout
    dup2(save_in, 0);
    dup2(save_out, 1);
    close(save_in);
    close(save_out);
}


// Main shell loop
int main(int argc, char* argv[]) {

    istream *input = &cin;
    ifstream file;

    // Batch file mode
    if (argc == 2) {
        file.open(argv[1]);
        input = &file;
    }

    string line;

    while (true) {
        if (input == &cin) {
            char cwd[1024];
            getcwd(cwd, sizeof(cwd));
            cout << cwd << " > ";
        }

        if (!getline(*input, line))
            break;

        process(line);
    }

    return 0;
}
