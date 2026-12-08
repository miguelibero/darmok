#include <darmok/task_taskflow.hpp>

namespace darmok
{
    ExecutorCallQueue::ExecutorCallQueue(tf::Executor& executor) noexcept
        : _executor{ executor }
    {
    }

    void ExecutorCallQueue::enqueueCall(std::function<void()> call)
    {
        _executor.silent_async(std::move(call));
    }
}
