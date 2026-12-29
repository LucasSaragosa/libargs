/**
 * @file `libargs.cpp`
 * @author Lucas Saragosa
 * @date 2025-05-06
 * @brief Command line implementation
 */

#include "libargs/libargs.hpp"

#include <filesystem>
#include <algorithm>
#include <iostream>
#include <set>

#define WRITEFMT(fmt, ...) { writ = snprintf(buffer, sizeof(buffer), fmt, __VA_ARGS__); state.LoggingCb(buffer, writ > 1024 ? 0 : writ); writ=0; }

namespace CommandLine
{
    
    namespace _Impl
    {
        
        _STD vector<_STD string> ParseArgsStack(int argc, const char* const* argv);
        
        bool MatchArgument(_STD string userArg, const TaskArgument& test);
        
        bool MatchesAnyArgument(_STD string userArg, const _STD vector<TaskArgument>& test);
        
        TaskInfo ResolveTask(const _STD vector<TaskInfo>& tasks, _STD string stackArg);
        
        int ParseUserArgument(const State& state, const _STD string& currentTask,
                              TaskArgument& arg, _STD vector<_STD string>& argsStack, const bool bNoPop);
        
        int ExecuteTask(const State& state, _STD vector<_STD string>& argsStack, const _STD vector<TaskInfo>& availableTasks);
        
        int DummyExecutorHelpTask(const _STD vector<TaskArgument>& arguments);
        
        void HelpList(const State& state, const TaskInfo& info, const _STD vector<TaskInfo>& tasks, const _STD vector<TaskArgument>& arguments);
        
        int PerformTaskExecutor(const State& state, const _STD vector<TaskArgument>& arguments,
                                const TaskInfo& task, const _STD vector<TaskInfo>& tasks);
        
    }
    
    static bool _CompareCaseInsensitive(const _STD string& lhs, const _STD string& rhs)
    {
        if (lhs.size() != rhs.size())
        {
            return false;
        }

        return _STD equal(lhs.begin(), lhs.end(), rhs.begin(), [](unsigned char a, unsigned char b)
        {
              return _STD tolower(a) == _STD tolower(b);
        });
    }
    
    static void _DefaultLoggingCallback(const char* const pBytes, int nbytes)
    {
        if(nbytes && pBytes && nbytes < 1024*1024)
        {
            LIBARGS_LOGGING_CALLBACK(pBytes, nbytes);
        }
    }
    
    State::State(const _STD string& name, int argc, char** argv, bool em, int maxTasks, LogCallback* lc)
        : ArgC(argc)
        , ArgV(const_cast<const char*const*>(argv))
        , MaxTasks(maxTasks)
        , Error("")
        , ErrorValue("")
        , ExplicitMode(em)
        , AppName(name)
        , TasksRun(0)
        , LoggingCb(lc ? lc : &_DefaultLoggingCallback)
    {
        
    }
    
    bool HasArgument(const _STD vector<TaskArgument>& args, const _STD string& arg)
    {
        for(const auto& test: args)
        {
            if(_Impl::MatchArgument(arg, test))
                return true;
        }
        return false;
    }
    
    _STD string GetStringArgument(const _STD vector<TaskArgument>& args, const _STD string& arg)
    {
        for(const auto& test: args)
        {
            if(_Impl::MatchArgument(arg, test))
                return test.StringValue;
        }
        return "";
    }
    
    int GetIntArgument(const _STD vector<TaskArgument>& args, const _STD string& arg)
    {
        for(const auto& test: args)
        {
            if(_Impl::MatchArgument(arg, test))
                return test.IntValue;
        }
        return 0;
    }
    
    double GetFloatArgument(const _STD vector<TaskArgument>& args, const _STD string& arg)
    {
        for(const auto& test: args)
        {
            if(_Impl::MatchArgument(arg, test))
                return test.FloatValue;
        }
        return 0.0;
    }
    
    bool GetBoolArgument(const _STD vector<TaskArgument>& args, const _STD string& arg)
    {
        for(const auto& test: args)
        {
            if(_Impl::MatchArgument(arg, test))
                return test.BoolValue;
        }
        return false;
    }
    
    _STD vector<_STD string> GetInputFiles(const _STD string& _path)
    {
        namespace fs = _STD filesystem;
        fs::path path = _path;
        
        if (fs::is_regular_file(path))
            return {fs::absolute(path).string()};
        
        if (!fs::is_directory(path))
        {
            return {};
        }
        
        _STD vector<_STD string> files;
        fs::path base = fs::absolute(path);
        
        for (const auto& file : fs::recursive_directory_iterator(base))
        {
            if (fs::is_regular_file(file))
            {
                fs::path rel = fs::relative(file.path(), base);
                files.push_back((path / rel).string());
            }
        }
        
        if (!files.empty())
        {
            return files;
        }
        
        return {};
    }
    
    namespace _Impl
    {
        
        int DummyExecutorHelpTask(const _STD vector<TaskArgument>& arguments)
        {
            return 0;
        }
        
        // can use buffer printing to as we create a std string dy buffer anyway
        static _STD string _ExplicitUsageValueType(const TaskArgument& arg, char (&buffer)[1024])
        {
            _STD string val = "???";
            switch(arg.Type)
            {
                case ArgumentType::STRING:
                    snprintf(buffer, sizeof(buffer), "value(=\"%s\")", arg.StringValue.c_str());
                    val = buffer;
                    break;
                case ArgumentType::INT:
                    snprintf(buffer, sizeof(buffer), "integer(=%d)", arg.IntValue);
                    val = buffer;
                    break;
                case ArgumentType::FLOAT:
                    snprintf(buffer, sizeof(buffer), "number(=%lf)", arg.FloatValue);
                    val = buffer;
                    break;
                case ArgumentType::BOOL:
                    val = "yes/no";
                    break;
                default:
                    break;
            }
            return val;
        }
        
        static void _PrintUsage(const State& state, const TaskInfo& task, char (&buffer)[1024],
                                const bool bPrintUsgStr, const bool bSingular, const bool bTwoTasks)
        {
            int writ = 0;
            if(bSingular)
            {
                if(bPrintUsgStr)
                {
                    WRITEFMT("Usage:\n\t%s", state.AppName.c_str());
                }
                else
                {
                    WRITEFMT("\t%s", state.AppName.c_str());
                }
            }
            else
            {
                if(bPrintUsgStr)
                {
                    WRITEFMT("Usage:\n\t%s %s", state.AppName.c_str(), task.Name.c_str());
                }
                else
                {
                    WRITEFMT("\t%s %s", state.AppName.c_str(), task.Name.c_str());
                }
            }
            if(task.Executor != &DummyExecutorHelpTask || !bTwoTasks)
            {
                if(state.ExplicitMode)
                {
                    for(const auto& req: task.RequiredArguments)
                    {
                        WRITEFMT(" <%s> %s", req.Name.c_str(), _ExplicitUsageValueType(req, buffer).c_str());
                    }
                    for(const auto& opt: task.OptionalArguments)
                    {
                        WRITEFMT(" [%s %s]", opt.Name.c_str(), _ExplicitUsageValueType(opt, buffer).c_str());
                    }
                }
                else
                {
                    for(const auto& req: task.RequiredArguments)
                    {
                        WRITEFMT(" <%s>", req.Name.c_str());
                    }
                    if(task.OptionalArguments.size() == 1)
                    {
                        WRITEFMT(" [%s]", task.OptionalArguments[0].Name.c_str());
                    }
                    else
                    {
                        for(const auto& opt: task.OptionalArguments)
                        {
                            if(opt.Type == ArgumentType::BOOL)
                            {
                                WRITEFMT(" [%s]", opt.Name.c_str());
                            }
                            else
                            {
                                WRITEFMT(" [%s %s]", opt.Name.c_str(), _ExplicitUsageValueType(opt, buffer).c_str());
                            }
                        }
                    }
                }
            }
            if(!task.Desc.empty())
            {
                WRITEFMT("\n\t%s", task.Desc.c_str());
            }
            WRITEFMT("%s", "\n\n");
        }
        
        void HelpList(const State& state, const TaskInfo& helpTask, const _STD vector<TaskInfo>& tasks, const _STD vector<TaskArgument>& arguments)
        {
            // Any too large just skip
            char buffer[1024];
            int writ = 0;
            if(helpTask.OptionalArguments.size() == 1 && !arguments.empty())
            {
                const _STD string queryTask = GetStringArgument(arguments, helpTask.OptionalArguments[0].Name);
                TaskInfo info = queryTask.empty() ? TaskInfo{} : ResolveTask(tasks, queryTask);
                if(!info.Name.empty())
                {
                    WRITEFMT("Command: %s %s\n", state.AppName.c_str(), info.Name.c_str());
                    _PrintUsage(state, info, buffer, true, tasks.size() == 1 || (info.DefaultTask && !state.ExplicitMode), tasks.size() == 2);
                }
                else
                {
                    WRITEFMT("At command '%s' - unknown task '%s'\n", helpTask.Name.c_str(), queryTask.c_str());
                }
            }
            else if(!tasks.empty())
            {
                if(tasks.size() == 1)
                {
                    _PrintUsage(state, tasks[0], buffer, true, true, false);
                }
                else
                {
                    WRITEFMT("%s", "\nList of available commands:\n");
                    for(const auto& task: tasks)
                    {
                        _PrintUsage(state, task, buffer, false, task.DefaultTask && !state.ExplicitMode, tasks.size() == 2);
                    }
                }
            }
        }
        
        int PerformTaskExecutor(const State& state, const _STD vector<TaskArgument>& arguments,
                                const TaskInfo& info, const _STD vector<TaskInfo>& tasks)
        {
            if(info.Executor == &DummyExecutorHelpTask)
            {
                HelpList(state, info, tasks, arguments);
                state.TasksRun++;
                return 0;
            }
            int result = info.Executor(arguments);
            state.TasksRun++;
            return result;
        }
        
        int ExecuteTask(const State& state, _STD vector<_STD string>& argsStack, const _STD vector<TaskInfo>& availableTasks)
        {
            if(argsStack.empty())
            {
                return LIBARGS_EXIT_OK;
            }
            _STD vector<TaskArgument> resolvedOptional{}, resolvedRequired{};
            TaskInfo curTask{};
            if(state.TasksRun >= state.MaxTasks)
            {
                return LIBARGS_EXIT_EXCEEDED_MAX_TASKS;
            }
            if(availableTasks.size() == 1)
            {
                curTask = availableTasks[0];
            }
            else
            {
                _STD string task = argsStack.back();
                curTask = ResolveTask(availableTasks, task);
                if(curTask.Name.empty())
                {
                    if(!state.ExplicitMode && state.TasksRun == 0)
                    {
                        // Use default task
                        for(const auto& t: availableTasks)
                        {
                            if(t.DefaultTask)
                            {
                                curTask = t;
                                break;
                            }
                        }
                    }
                    if(curTask.Name.empty())
                    {
                        state.Error = task;
                        return LIBARGS_EXIT_UNKNOWN_TASK;
                    }
                }
                else
                {
                    argsStack.pop_back();
                }
            }
            if(!state.ExplicitMode)
            {
                for(const auto& requiredArg: curTask.RequiredArguments)
                {
                    if(argsStack.empty())
                    {
                        state.Error = requiredArg.Name;
                        state.ErrorValue = curTask.Name;
                        return LIBARGS_EXIT_MISSING_ARGUMENT;
                    }
                    TaskArgument resolvedArg = requiredArg;
                    int parseResult = ParseUserArgument(state, curTask.Name, resolvedArg, argsStack, false);
                    if(parseResult != LIBARGS_EXIT_OK)
                    {
                        return parseResult;
                    }
                    resolvedRequired.push_back(resolvedArg);
                }
            }
            bool bFoundOptional = false;
            if(!state.ExplicitMode && curTask.OptionalArguments.size() == 1
               && curTask.OptionalArguments[0].Type != ArgumentType::BOOL
               && curTask.OptionalArguments[0].Type != ArgumentType::NONE
               && !argsStack.empty()
               && !MatchArgument(argsStack.back(), curTask.OptionalArguments[0]))
            {
                TaskArgument resolvedArg = curTask.OptionalArguments[0];
                int parseResult = ParseUserArgument(state, curTask.Name, resolvedArg, argsStack, true);
                if(parseResult == LIBARGS_EXIT_OK)
                {
                    bFoundOptional = true;
                    resolvedOptional.push_back(resolvedArg);
                    argsStack.pop_back();
                }
            }
            while(!argsStack.empty() && !bFoundOptional)
            {
                _STD string arg = argsStack.back();
                argsStack.pop_back();
                bool bResolvedThisArg = false;
                if(state.ExplicitMode)
                {
                    for(const auto& requiredArg: curTask.RequiredArguments)
                    {
                        if(MatchArgument(arg, requiredArg))
                        {
                            if(MatchesAnyArgument(arg, resolvedRequired))
                            {
                                state.Error = arg;
                                state.ErrorValue = curTask.Name;
                                return LIBARGS_EXIT_DUPLICATE_ARGUMENT;
                            }
                            TaskArgument resolvedArg = requiredArg;
                            int parseResult = ParseUserArgument(state, curTask.Name, resolvedArg, argsStack, false);
                            if(parseResult != LIBARGS_EXIT_OK)
                            {
                                return parseResult;
                            }
                            resolvedRequired.push_back(resolvedArg);
                            bResolvedThisArg = true;
                            break;
                        }
                    }
                }
                if(bResolvedThisArg)
                    continue;
                for(const auto& optionalArg: curTask.OptionalArguments)
                {
                    if(MatchArgument(arg, optionalArg))
                    {
                        if(MatchesAnyArgument(arg, resolvedOptional))
                        {
                            state.Error = arg;
                            state.ErrorValue = curTask.Name;
                            return LIBARGS_EXIT_DUPLICATE_ARGUMENT;
                        }
                        TaskArgument resolvedArg = optionalArg;
                        int parseResult = ParseUserArgument(state, curTask.Name, resolvedArg, argsStack, false);
                        if(parseResult != LIBARGS_EXIT_OK)
                        {
                            return parseResult;
                        }
                        resolvedOptional.push_back(resolvedArg);
                        bResolvedThisArg = true;
                        break;
                    }
                }
                if(bResolvedThisArg)
                    continue;
                if(ResolveTask(availableTasks, arg).Name.length())
                {
                    argsStack.push_back(_STD move(arg));
                    break;
                }
                state.Error = arg;
                state.ErrorValue = curTask.Name;
                return LIBARGS_EXIT_EXTRANEOUS_ARGUMENT;
            }
            if(state.ExplicitMode)
            {
                for(const auto& require: curTask.RequiredArguments)
                {
                    if(MatchesAnyArgument(require.Name, resolvedRequired))
                        continue;
                    state.Error = require.Name;
                    state.ErrorValue = curTask.Name;
                    return LIBARGS_EXIT_MISSING_ARGUMENT;
                }
            }
            resolvedRequired.insert(resolvedRequired.end(),
                                    _STD make_move_iterator(resolvedOptional.begin()),
                                    _STD make_move_iterator(resolvedOptional.end()));
            return PerformTaskExecutor(state, resolvedRequired, curTask, availableTasks);
        }
        
        TaskInfo ResolveTask(const _STD vector<TaskInfo>& tasks, _STD string stackArg)
        {
            for(const auto& task: tasks)
                if(_CompareCaseInsensitive(stackArg, task.Name))
                    return task;
            return {};
        }
        
        int ParseUserArgument(const State& state, const _STD string& currentTask,
                              TaskArgument& arg, _STD vector<_STD string>& argsStack, const bool bNoPop)
        {
            if(arg.Type == ArgumentType::NONE)
            {
                return LIBARGS_EXIT_OK;
            }
            if(argsStack.size() == 0 && arg.Type != ArgumentType::BOOL && !state.ExplicitMode)
            {
                state.ErrorValue = currentTask;
                state.Error = arg.Name;
                return LIBARGS_EXIT_MISSING_ARGUMENT;
            }
            if(arg.Type == ArgumentType::BOOL)
            {
                if(state.ExplicitMode)
                {
                    _STD string boolVal = argsStack.back();
                    if(!bNoPop)
                        argsStack.pop_back();
                    if(boolVal[0] == 't' || boolVal[0] == 'T' ||  boolVal[0] == 'y' || boolVal[0] == 'Y')
                        arg.BoolValue = true;
                    else if(boolVal[0] == 'f' || boolVal[0] == 'F' ||  boolVal[0] == 'n' || boolVal[0] == 'N')
                        arg.BoolValue = false;
                    else
                    {
                        state.ErrorValue = boolVal;
                        state.Error = currentTask;
                        return LIBARGS_EXIT_BAD_BOOLEAN_INPUT;
                    }
                }
                else
                {
                    arg.BoolValue = !arg.BoolValue;
                }
            }
            else if(arg.Type == ArgumentType::INT)
            {
                _STD string intVal = argsStack.back();
                if(!bNoPop)
                    argsStack.pop_back();
                int val{};
                if(sscanf(intVal.c_str(), "%d", &val) != 1)
                {
                    state.ErrorValue = intVal;
                    state.Error = currentTask;
                    return LIBARGS_EXIT_BAD_INTEGER_INPUT;
                }
                arg.IntValue = val;
            }
            else if(arg.Type == ArgumentType::FLOAT)
            {
                _STD string intVal = argsStack.back();
                if(!bNoPop)
                    argsStack.pop_back();
                double val{};
                if(sscanf(intVal.c_str(), "%lf", &val) != 1)
                {
                    state.ErrorValue = intVal;
                    state.Error = currentTask;
                    return LIBARGS_EXIT_BAD_FLOAT_INPUT;
                }
                arg.FloatValue = val;
            }
            else if(arg.Type == ArgumentType::STRING)
            {
                _STD string strVal = argsStack.back();
                if(!bNoPop)
                    argsStack.pop_back();
                arg.StringValue = strVal;
            }
            else
            {
                state.Error = "Corrupt memory";
                return LIBARGS_EXIT_INTERNAL_ERROR;
            }
            return LIBARGS_EXIT_OK;
        }
        
        bool MatchesAnyArgument(_STD string userArg, const _STD vector<TaskArgument>& test)
        {
            for(const auto& task: test)
                if(MatchArgument(userArg, task))
                    return true;
            return false;
        }
        
        bool MatchArgument(_STD string userArg, const TaskArgument& test)
        {
            if(_CompareCaseInsensitive(test.Name, userArg))
                return true;
            for(const auto& arg: test.Aliases)
            {
                if(_CompareCaseInsensitive(userArg, arg))
                    return true;
            }
            return false;
        }
        
    }
    
    _STD vector<_STD string> ParseArgsStack(int argc, const char* const* argv)
    {
        _STD vector<_STD string> args{};
        for (int i = argc-1; i >= 1; i--)
        {
            args.emplace_back(argv[i]);
        }
        return args;
    }
    
    void PrintUsage(const State& state, const _STD vector<TaskInfo>& tasks, const _STD string& taskName)
    {
        char buffer[1024];
        for(const auto& task : tasks)
        {
            if(_CompareCaseInsensitive(task.Name, taskName))
            {
                _Impl::_PrintUsage(state, task, buffer, true, tasks.size() == 1, tasks.size() == 2);
                return;
            }
        }
    }
    
    void PrintHelpList(const State& state, const _STD vector<TaskInfo>& tasks)
    {
        _Impl::HelpList(state, {}, tasks, {});
    }
    
    bool PrintErrorInfo(const State& state, int error)
    {
        char buffer[1024];
        int writ=0;
        switch(error)
        {
            case LIBARGS_EXIT_UNKNOWN_TASK:
                WRITEFMT("\nUnknown command '%s'\n", state.Error.c_str());
                return true;
            case LIBARGS_EXIT_BAD_FLOAT_INPUT:
                WRITEFMT("\nAt parameter '%s': invalid float value '%s'\n", state.Error.c_str(), state.ErrorValue.c_str());
                break;
            case LIBARGS_EXIT_BAD_BOOLEAN_INPUT:
                WRITEFMT("\nAt parameter '%s': invalid boolean value '%s'\n", state.Error.c_str(), state.ErrorValue.c_str());
                break;
            case LIBARGS_EXIT_BAD_INTEGER_INPUT:
                WRITEFMT("\nAt parameter '%s': invalid integer value '%s'\n", state.Error.c_str(), state.ErrorValue.c_str());
                break;
            case LIBARGS_EXIT_MISSING_ARGUMENT:
                WRITEFMT("\nFor command '%s': unsupplied required parameter: '%s'\n", state.ErrorValue.c_str(), state.Error.c_str());
                return true;
            case LIBARGS_EXIT_DUPLICATE_ARGUMENT:
                WRITEFMT("\nFor command '%s': parameter specified more than once: '%s'\n", state.ErrorValue.c_str(), state.Error.c_str());
                break;
            case LIBARGS_EXIT_EXTRANEOUS_ARGUMENT:
                WRITEFMT("\nFor command '%s': extraneous parameter: '%s'\n", state.ErrorValue.c_str(), state.Error.c_str());
                return true;
            case LIBARGS_EXIT_EXCEEDED_MAX_TASKS:
                WRITEFMT("\nCannot run '%s' and remaining commands, reached max tasks\n", state.Error.c_str());
                break;
            default:
                break;
        }
        return false;
    }
    
    int GuardedMain(const State& state, const _STD vector<TaskInfo>& tasks)
    {
        if(tasks.empty())
        {
            return LIBARGS_EXIT_NO_DEFAULT_TASK;
        }
        {
            bool bHasDefaultTask = false;
            for(const auto& task : tasks)
            {
                if(task.DefaultTask)
                {
                    if(bHasDefaultTask)
                    {
                        return LIBARGS_EXIT_DUPLICATE_TASK;
                    }
                    bHasDefaultTask = true;
                }
                bool bFound = false;
                for(const auto& taskInner : tasks)
                {
                    if(_CompareCaseInsensitive(taskInner.Name, task.Name))
                    {
                        if(bFound)
                        {
                            state.Error = taskInner.Name;
                            return LIBARGS_EXIT_DUPLICATE_TASK;
                        }
                        else
                        {
                            bFound = true;
                        }
                    }
                }
                _STD set<_STD string> args{};
                for(const auto& arg: task.RequiredArguments)
                    args.insert(arg.Name);
                for(const auto& arg: task.OptionalArguments)
                    args.insert(arg.Name);
                if(args.size() < task.OptionalArguments.size() + task.RequiredArguments.size())
                {
                    state.Error = task.Name;
                    return LIBARGS_EXIT_DUPLICATE_TASK_ARG;
                }
            }
        }
        _STD vector<_STD string> argsStack = ParseArgsStack(state.ArgC, state.ArgV);
        if(argsStack.size() == 0)
        {
            for(auto& task: tasks)
            {
                if(task.DefaultTask)
                {
                    if(!task.RequiredArguments.empty())
                    {
                        state.Error = task.RequiredArguments[0].Name;
                        state.ErrorValue = task.Name;
                        return LIBARGS_EXIT_MISSING_ARGUMENT;
                    }
                    return _Impl::PerformTaskExecutor(state, {}, task, tasks);
                }
            }
            return LIBARGS_EXIT_NO_DEFAULT_TASK;
        }
        else
        {
            while(!argsStack.empty())
            {
                int result = _Impl::ExecuteTask(state, argsStack, tasks);
                if(result != LIBARGS_EXIT_OK)
                    return result;
            }
        }
        return LIBARGS_EXIT_OK;
    }
    
    void PrintErrorInfoAndUsage(const State& state, const _STD vector<TaskInfo>& tasks, int error)
    {
        if(error != LIBARGS_EXIT_OK && PrintErrorInfo(state, error))
        {
            CommandLine::PrintHelpList(state, tasks);
        }
    }
    
    TaskBuilder& TaskBuilder::HelpList(const _STD string& task, const _STD initializer_list<_STD string>& aliases)
    {
        _Cache.RequiredArguments.clear();
        _Cache.OptionalArguments.clear();
        Optional(task, "", aliases);
        return Executor(&_Impl::DummyExecutorHelpTask);
    }
    
    TaskBuilder& TaskBuilder::Default()
    {
        _Cache.DefaultTask = true;
        return *this;
    }
    
    TaskBuilder& TaskBuilder::Executor(TaskExecutor* pExec)
    {
        _Cache.Executor = pExec;
        return *this;
    }
    
    TaskBuilder& TaskBuilder::Description(const _STD string& desc)
    {
        _Cache.Desc = desc;
        return *this;
    }
    
    TaskBuilder& TaskBuilder::Name(const _STD string& name)
    {
        _Cache.Name = name;
        return *this;
    }
    
    TaskBuilder& TaskBuilder::Arg(const _STD string& name, ArgumentType type, const _STD initializer_list<_STD string>& aliases)
    {
        TaskArgument arg{};
        arg.Name = name;
        arg.Type = type;
        arg.Aliases = aliases;
        _Cache.RequiredArguments.push_back(arg);
        return *this;
    }
    
    TaskBuilder& TaskBuilder::Optional(const _STD string& name, const _STD string& defaultValue, const _STD initializer_list<_STD string>& aliases)
    {
        TaskArgument arg{};
        arg.Name = name;
        arg.Type = ArgumentType::STRING;
        arg.StringValue = defaultValue;
        arg.Aliases = aliases;
        _Cache.OptionalArguments.push_back(arg);
        return *this;
    }
    
    TaskBuilder& TaskBuilder::Optional(const _STD string& name, int defaultValue, const _STD initializer_list<_STD string>& aliases)
    {
        TaskArgument arg{};
        arg.Name = name;
        arg.Type = ArgumentType::INT;
        arg.IntValue = defaultValue;
        arg.Aliases = aliases;
        _Cache.OptionalArguments.push_back(arg);
        return *this;
    }
    
    TaskBuilder& TaskBuilder::Optional(const _STD string& name, bool defaultValue, const _STD initializer_list<_STD string>& aliases)
    {
        TaskArgument arg{};
        arg.Name = name;
        arg.Type = ArgumentType::BOOL;
        arg.BoolValue = defaultValue;
        arg.Aliases = aliases;
        _Cache.OptionalArguments.push_back(arg);
        return *this;
    }
    
    TaskBuilder& TaskBuilder::Optional(const _STD string& name, double defaultValue, const _STD initializer_list<_STD string>& aliases)
    {
        TaskArgument arg{};
        arg.Name = name;
        arg.Type = ArgumentType::FLOAT;
        arg.FloatValue = defaultValue;
        arg.Aliases = aliases;
        _Cache.OptionalArguments.push_back(arg);
        return *this;
    }
    
    void TaskBuilder::Build()
    {
        _TaskArray.push_back(_STD move(_Cache));
    }
    
    TaskBuilder::TaskBuilder(_STD vector<CommandLine::TaskInfo> &tasks) : _TaskArray(tasks), _Cache{}
    {
    }
    
    TaskBuilder TaskBuilder::Task(_STD vector<CommandLine::TaskInfo> &tasks)
    {
        return TaskBuilder(tasks);
    }
    
}
