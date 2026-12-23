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

#define COMMAND_LINE_EXIT_OK                  0xA000
#define COMMAND_LINE_EXIT_NO_DEFAULT_TASK     0xA001
#define COMMAND_LINE_EXIT_DUPLICATE_ARGUMENT  0xA002 /* state.Error = arg.Name */
#define COMMAND_LINE_EXIT_EXTRANEOUS_ARGUMENT 0xA003 /* state.Error = arg.Name */
#define COMMAND_LINE_EXIT_MISSING_ARGUMENT    0xA004 /* state.Error = arg.Name */
#define COMMAND_LINE_EXIT_BAD_BOOLEAN_INPUT   0xA005 /* state.Error = arg.Name, state.ErrorValue  */
#define COMMAND_LINE_EXIT_BAD_INTEGER_INPUT   0xA006 /* state.Error = arg.Name, state.ErrorValue */
#define COMMAND_LINE_EXIT_BAD_FLOAT_INPUT     0xA007 /* state.Error = arg.Name, state.ErrorValue */
#define COMMAND_LINE_EXIT_UNKNOWN_TASK        0xA008 /* state.Error = task.Name */
#define COMMAND_LINE_EXIT_INTERNAL_ERROR      0xA009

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
        
        void Build();
        
    private:
        
        TaskBuilder(_STD vector<CommandLine::TaskInfo>& tasks);

        _STD vector<CommandLine::TaskInfo>& _TaskArray;
        TaskInfo                            _Cache;
        
    };
    
    struct State
    {
        
        mutable _STD string Error;
        mutable _STD string ErrorValue;
        
        int                MaxTasks;
        int                ArgC;
        const char* const* ArgV;
        bool               ExplicitMode;
        
        State(int argc, char** argv, bool explicitMode, int maxTasks = 1);
        
    };
    
    int GuardedMain(const State& state, const _STD vector<TaskInfo>& tasks);
    
    _STD string GetStringArgument(const std::vector<TaskArgument>& args, const _STD string& arg, const _STD string& def);
    
    int GetIntArgument(const std::vector<TaskArgument>& args, const _STD string& arg);
    
    bool GetBoolArgument(const std::vector<TaskArgument>& args, const _STD string& arg);
    
    bool GetFloatArgument(const std::vector<TaskArgument>& args, const _STD string& arg);
    
    bool HasArgument(const std::vector<TaskArgument>& args, const _STD string& arg);
    
    _STD vector<_STD string> GetInputFiles(const _STD string& path);
    
    namespace _Impl
    {
        
        _STD vector<_STD string> ParseArgsStack(int argc, const char* const* argv);
        
        bool MatchArgument(_STD string userArg, const TaskArgument& test);
        
        bool MatchesAnyArgument(_STD string userArg, const _STD vector<TaskArgument>& test);
        
        TaskInfo ResolveTask(const _STD vector<TaskInfo>& tasks, _STD string stackArg);
        
        int ParseUserArgument(const State& state, const _STD string& currentTask, TaskArgument& arg, _STD vector<_STD string>& argsStack);
        
        int ExecuteTask(const State& state, _STD vector<_STD string>& argsStack, const _STD vector<TaskInfo>& availableTasks);
        
    }
    
}

#endif
