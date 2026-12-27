/**
 * @file `libargs.hpp`
 * @author Lucas Saragosa
 * @date 2025-05-06
 * @brief Command line shared header
 */

#ifndef _LIBARGS_H
#define _LIBARGS_H

#include <vector>
#include <cstdint>
#include <initializer_list>

#ifndef _STD
#define _STD ::std::
#endif

#ifndef LIBARGS_LOGGING_CALLBACK
#define LIBARGS_LOGGING_CALLBACK(pChars, nBytes) { _STD fwrite(pChars, sizeof(*pChars), nBytes, stdout); }
#endif

#define LIBARGS_EXIT_OK                  0xA000
#define LIBARGS_EXIT_NO_DEFAULT_TASK     0xA001
#define LIBARGS_EXIT_DUPLICATE_ARGUMENT  0xA002 /* state.Error = arg.Name, state.ErrorValue=task */
#define LIBARGS_EXIT_EXTRANEOUS_ARGUMENT 0xA003 /* state.Error = arg.Name, state.ErrorValue=task */
#define LIBARGS_EXIT_MISSING_ARGUMENT    0xA004 /* state.Error = arg.Name, state.ErrorValue=task*/
#define LIBARGS_EXIT_BAD_BOOLEAN_INPUT   0xA005 /* state.Error = arg.Name, state.ErrorValue  */
#define LIBARGS_EXIT_BAD_INTEGER_INPUT   0xA006 /* state.Error = arg.Name, state.ErrorValue */
#define LIBARGS_EXIT_BAD_FLOAT_INPUT     0xA007 /* state.Error = arg.Name, state.ErrorValue */
#define LIBARGS_EXIT_UNKNOWN_TASK        0xA008 /* state.Error = task.Name */
#define LIBARGS_EXIT_EXCEEDED_MAX_TASKS  0xA009 /* state.Error = task.Name */
#define LIBARGS_EXIT_DUPLICATE_TASK      0xA00A /* two same task names / more than one default*/
#define LIBARGS_EXIT_DUPLICATE_TASK_ARG  0xA00B /* state.Error = task.Name, duplicate argument*/
#define LIBARGS_EXIT_INTERNAL_ERROR      0xA00C

namespace CommandLine
{
    
    enum ArgumentType
    {
        NONE, STRING, INT, BOOL, FLOAT,
    };
    
    struct TaskArgument
    {
        
        _STD string              Name;
        ArgumentType             Type;
        _STD vector<_STD string> Aliases;
        
        _STD string StringValue;
        double FloatValue;
        int IntValue;
        bool BoolValue;
        
        TaskArgument() = default;
        
    };
    
    using TaskExecutor = int (const _STD vector<TaskArgument>& args);
    using LogCallback = void (const char* const pString, int nchars);
    
    struct TaskInfo
    {
        
        _STD string               Name;
        _STD string               Desc;
        TaskExecutor*             Executor;
        std::vector<TaskArgument> RequiredArguments;
        std::vector<TaskArgument> OptionalArguments;
        bool                      DefaultTask = false;
        
        TaskInfo() = default;
        
    };
    
    /**
     Use the TaskBuilder to build tasks into the given task array to pass into GuardedMain. Must call Name and Executor.
     */
    class TaskBuilder
    {
    public:
        
        static TaskBuilder Task(_STD vector<CommandLine::TaskInfo>& tasks);
        
        TaskBuilder& Default();
        TaskBuilder& Executor(TaskExecutor* pExec);
        TaskBuilder& Description(const _STD string& desc);
        TaskBuilder& Name(const _STD string& name);
        TaskBuilder& Arg(const _STD string& name, ArgumentType type, const _STD initializer_list<_STD string>& aliases = {});
        TaskBuilder& Optional(const _STD string& name, const _STD string& defaultValue, const _STD initializer_list<_STD string>& aliases = {});
        TaskBuilder& Optional(const _STD string& name, int defaultValue, const _STD initializer_list<_STD string>& aliases = {});
        TaskBuilder& Optional(const _STD string& name, bool defaultValue, const _STD initializer_list<_STD string>& aliases = {});
        TaskBuilder& Optional(const _STD string& name, double defaultValue, const _STD initializer_list<_STD string>& aliases = {});

        /**
         Sets this task as the help task which prints all tasks and argument information.
         This just assigns the executor, displayed in english. Still provide name and if it
         should be the default. Pass the name (and aliases) of the single optional argument
         this task takes (the specific task to query about, else all are displayed).
         */
        TaskBuilder& HelpList(const _STD string& specificArg, const _STD initializer_list<_STD string>& aliases = {});
        
        void Build();
    
        // for string literals, const char* ,const char[N] and no nullptrs
        template <typename T>
        TaskBuilder& Optional(const _STD string&, T*, const _STD initializer_list<_STD string>& aliases = {}) = delete;
        
        TaskBuilder& Optional(const _STD string&, _STD nullptr_t, const _STD initializer_list<_STD string>& aliases = {}) = delete;
        
        template <>
        inline TaskBuilder& Optional<const char>(const _STD string&, const char*, const _STD initializer_list<_STD string>& aliases);
        
    private:
        
        TaskBuilder(_STD vector<CommandLine::TaskInfo>& tasks);

        _STD vector<CommandLine::TaskInfo>& _TaskArray;
        TaskInfo                            _Cache;
        
    };
    
    struct State
    {
        
        mutable _STD string Error;
        mutable _STD string ErrorValue;
        mutable int         TasksRun;
        const _STD string   AppName;
        
        const int          MaxTasks;
        const int          ArgC;
        const char* const* ArgV;
        const bool         ExplicitMode;
        LogCallback* const LoggingCb;
        
        State(const _STD string& appName, int argc, char** argv,
              bool explicitMode, int maxTasks = 1, LogCallback* pCustomLogCb = nullptr);
        
    };
    
    /**
     Runs the application executors matching any of the task info arguments, returning a LIBARGS EXIT macro.
     */
    int GuardedMain(const State& state, const _STD vector<TaskInfo>& tasks);
    
    /**
     Prints the usage of the given task to the log.
     */
    void PrintUsage(const State& state, const _STD vector<TaskInfo>& tasks, const _STD string& task);
    
    /**
     Prints the help list directly.
     */
    void PrintHelpList(const State& state, const _STD vector<TaskInfo>& tasks);
    
    /**
     Prints the error and information returned by GuardedMain if not LIBARGS EXIT OK.
     Returns if print help list should be called to show all commands (eg for an unknown command)
     */
    bool PrintErrorInfo(const State& state, int error);
    
    /**
     Helper. Combination of PrintErrorInfo and PrintHelpList. Expands to 'if printerror info then print help list'
     */
    void PrintErrorInfoAndUsage(const State& state, const _STD vector<TaskInfo>& tasks, int error);
    
    /**
     Gets a string argument from its name.
     */
    _STD string GetStringArgument(const std::vector<TaskArgument>& args, const _STD string& arg);
    
    /**
     Gets a integer argument from its name.
     */
    int GetIntArgument(const std::vector<TaskArgument>& args, const _STD string& arg);
    
    /**
     Gets a boolean argument from its name.
     */
    bool GetBoolArgument(const std::vector<TaskArgument>& args, const _STD string& arg);
    
    /**
     Gets a floating point argument from its name.
     */
    double GetFloatArgument(const std::vector<TaskArgument>& args, const _STD string& arg);
    
    /**
     Returns if the given optional argument was passed in to this task.
     */
    bool HasArgument(const std::vector<TaskArgument>& args, const _STD string& arg);
    
    /**
     Recursively gets all of the file paths inside the given directory path.
     */
    _STD vector<_STD string> GetInputFiles(const _STD string& path);
    
}

// ** INLINES **

template <>
inline CommandLine::TaskBuilder& CommandLine::TaskBuilder::Optional<const char>(const _STD string& n,
            const char* v, const _STD initializer_list<_STD string>& aliases)
{
    return Optional(n, _STD string(v), aliases);
}

#endif
