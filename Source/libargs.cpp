/**
 * @file `libargs.cpp`
 * @author Lucas Saragosa
 * @date 2025-05-06
 * @brief Command line implementation
 */

#include "libargs/libargs.hpp"

#include <filesystem>
#include <algorithm>

namespace CommandLine
{
    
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
    
    State::State(int argc, char** argv, bool em, int maxTasks)
        : ArgC(argc)
        , ArgV(const_cast<const char*const*>(argv))
        , MaxTasks(maxTasks)
        , Error("")
        , ErrorValue("")
        , ExplicitMode(em)
    {
        
    }
    
    bool HasArgument(const _STD vector<TaskArgument>& args, _STD string arg)
    {
        for(const auto& test: args)
        {
            if(_Impl::MatchArgument(arg, test))
                return true;
        }
        return false;
    }
    
    _STD string GetStringArgument(const _STD vector<TaskArgument>& args, _STD string arg)
    {
        for(const auto& test: args)
        {
            if(_Impl::MatchArgument(arg, test))
                return test.StringValue;
        }
        return "";
    }
    
    int GetIntArgument(const _STD vector<TaskArgument>& args, _STD string arg)
    {
        for(const auto& test: args)
        {
            if(_Impl::MatchArgument(arg, test))
                return test.IntValue;
        }
        return 0;
    }
    
    double GetFloatArgument(const _STD vector<TaskArgument>& args, _STD string arg)
    {
        for(const auto& test: args)
        {
            if(_Impl::MatchArgument(arg, test))
                return test.FloatValue;
        }
        return 0.0;
    }
    
    bool GetBoolArgument(const _STD vector<TaskArgument>& args, _STD string arg)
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
        namespace fs = std::filesystem;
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
        
        int ExecuteTask(const State& state, _STD vector<_STD string>& argsStack, const _STD vector<TaskInfo>& availableTasks)
        {
            if(argsStack.empty())
            {
                return COMMAND_LINE_EXIT_OK;
            }
            _STD vector<TaskArgument> resolvedOptional{}, resolvedRequired{};
            TaskInfo curTask;
            if(availableTasks.size() == 1)
            {
                curTask = availableTasks[0];
            }
            else
            {
                _STD string task = argsStack.back();
                argsStack.pop_back();
                curTask = ResolveTask(availableTasks, task);
            }
            if(curTask.Name.length() == 0)
            {
                return COMMAND_LINE_EXIT_UNKNOWN_TASK;
            }
            if(!state.ExplicitMode)
            {
                for(const auto& requiredArg: curTask.RequiredArguments)
                {
                    if(argsStack.empty())
                    {
                        state.Error = requiredArg.Name;
                        return COMMAND_LINE_EXIT_MISSING_ARGUMENT;
                    }
                    TaskArgument resolvedArg = requiredArg;
                    int parseResult = ParseUserArgument(state, curTask.Name, resolvedArg, argsStack);
                    if(parseResult != COMMAND_LINE_EXIT_OK)
                    {
                        return parseResult;
                    }
                    resolvedRequired.push_back(resolvedArg);
                }
            }
            for(;;)
            {
                if(argsStack.empty())
                    break;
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
                                return COMMAND_LINE_EXIT_DUPLICATE_ARGUMENT;
                            }
                            TaskArgument resolvedArg = requiredArg;
                            int parseResult = ParseUserArgument(state, curTask.Name, resolvedArg, argsStack);
                            if(parseResult != COMMAND_LINE_EXIT_OK)
                            {
                                return parseResult;
                            }
                            resolvedRequired.push_back(resolvedArg);
                            bResolvedThisArg = true;
                            break;
                        }
                    }
                    if(bResolvedThisArg)
                        continue;
                }
                for(const auto& optionalArg: curTask.OptionalArguments)
                {
                    if(MatchArgument(arg, optionalArg))
                    {
                        if(MatchesAnyArgument(arg, resolvedOptional))
                        {
                            state.Error = arg;
                            return COMMAND_LINE_EXIT_DUPLICATE_ARGUMENT;
                        }
                        TaskArgument resolvedArg = optionalArg;
                        int parseResult = ParseUserArgument(state, curTask.Name, resolvedArg, argsStack);
                        if(parseResult != COMMAND_LINE_EXIT_OK)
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
                    argsStack.push_back(std::move(arg));
                    break;
                }
                state.Error = arg;
                return COMMAND_LINE_EXIT_EXTRANEOUS_ARGUMENT;
            }
            if(state.ExplicitMode)
            {
                for(const auto& require: curTask.RequiredArguments)
                {
                    if(MatchesAnyArgument(require.Name, resolvedRequired))
                        continue;
                    state.Error = require.Name;
                    return COMMAND_LINE_EXIT_MISSING_ARGUMENT;
                }
            }
            resolvedRequired.insert(resolvedRequired.end(),
                                    _STD make_move_iterator(resolvedOptional.begin()),
                                    _STD make_move_iterator(resolvedOptional.end()));
            return curTask.Executor(resolvedRequired);
        }
        
        TaskInfo ResolveTask(const _STD vector<TaskInfo>& tasks, _STD string stackArg)
        {
            for(const auto& task: tasks)
                if(_CompareCaseInsensitive(stackArg, task.Name))
                    return task;
            return {};
        }
        
        int ParseUserArgument(const State& state, const _STD string& currentTask, TaskArgument& arg, _STD vector<_STD string>& argsStack)
        {
            if(arg.Type == ArgumentType::NONE)
            {
                return COMMAND_LINE_EXIT_OK;
            }
            if(argsStack.size() == 0)
            {
                return COMMAND_LINE_EXIT_MISSING_ARGUMENT;
            }
            if(arg.Type == ArgumentType::BOOL)
            {
                _STD string boolVal = argsStack.back();
                argsStack.pop_back();
                if(boolVal[0] == 't' || boolVal[0] == 'T' ||  boolVal[0] == 'y' || boolVal[0] == 'Y')
                    arg.BoolValue = true;
                else if(boolVal[0] == 'f' || boolVal[0] == 'F' ||  boolVal[0] == 'n' || boolVal[0] == 'N')
                    arg.BoolValue = false;
                else
                {
                    state.ErrorValue = boolVal;
                    state.Error = currentTask;
                    return COMMAND_LINE_EXIT_BAD_BOOLEAN_INPUT;
                }
            }
            else if(arg.Type == ArgumentType::INT)
            {
                _STD string intVal = argsStack.back();
                argsStack.pop_back();
                int val{};
                if(sscanf(intVal.c_str(), "%d", &val) != 1)
                {
                    state.ErrorValue = intVal;
                    state.Error = currentTask;
                    return COMMAND_LINE_EXIT_BAD_INTEGER_INPUT;
                }
                arg.IntValue = val;
            }
            else if(arg.Type == ArgumentType::FLOAT)
            {
                _STD string intVal = argsStack.back();
                argsStack.pop_back();
                double val{};
                if(sscanf(intVal.c_str(), "%lf", &val) != 1)
                {
                    state.ErrorValue = intVal;
                    state.Error = currentTask;
                    return COMMAND_LINE_EXIT_BAD_FLOAT_INPUT;
                }
                arg.FloatValue = val;
            }
            else if(arg.Type == ArgumentType::STRING)
            {
                _STD string strVal = argsStack.back();
                argsStack.pop_back();
                arg.StringValue = strVal;
            }
            else
            {
                state.Error = "Corrupt memory";
                return COMMAND_LINE_EXIT_INTERNAL_ERROR;
            }
            return COMMAND_LINE_EXIT_OK;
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
    
    int GuardedMain(const State& state, const _STD vector<TaskInfo>& tasks)
    {
        if(tasks.empty())
        {
            return COMMAND_LINE_EXIT_NO_DEFAULT_TASK;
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
                        return COMMAND_LINE_EXIT_MISSING_ARGUMENT;
                    }
                    return task.Executor({});
                }
            }
            return COMMAND_LINE_EXIT_NO_DEFAULT_TASK;
        }
        else
        {
            while(argsStack.size())
            {
                int result = _Impl::ExecuteTask(state, argsStack, tasks);
                if(result != COMMAND_LINE_EXIT_OK)
                    return result;
            }
        }
        return COMMAND_LINE_EXIT_OK;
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
        _TaskArray.push_back(std::move(_Cache));
    }
    
    TaskBuilder::TaskBuilder(_STD vector<CommandLine::TaskInfo> &tasks) : _TaskArray(tasks), _Cache{}
    {
    }
    
    TaskBuilder TaskBuilder::Task(_STD vector<CommandLine::TaskInfo> &tasks)
    {
        return TaskBuilder(tasks);
    }
    
}
