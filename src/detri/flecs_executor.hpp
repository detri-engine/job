#pragma once

#include <memory>
#include <flecs.h>

namespace detri
{
    ecs_os_thread_t flecs_task_new(ecs_os_thread_callback_t callback, void* param) noexcept;
    void* flecs_task_join(ecs_os_thread_t task) noexcept;

    class flecs_executor
    {
    public:
        explicit flecs_executor(size_t num_threads);
        ~flecs_executor() noexcept;

    private:
        struct impl;
        std::unique_ptr<impl> m_impl;

        static impl* s_impl;

        friend ecs_os_thread_t flecs_task_new(ecs_os_thread_callback_t, void*) noexcept;
        friend void* flecs_task_join(ecs_os_thread_t) noexcept;
    };
}
