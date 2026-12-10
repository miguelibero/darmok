#include <darmok/task_taskflow.hpp>
#include <functional>
#include <taskflow/core/executor.hpp>
#include <utility>

namespace darmok
{
    ExecutorCallQueue::ExecutorCallQueue(tf::Executor& executor) noexcept
        : _executor{executor}
    {
    }

    void ExecutorCallQueue::enqueueCall(std::function<void()> call)
    {
        _executor.silent_async(std::move(call));
    }
} // namespace darmok
