#include "detri/flecs_executor.hpp"
#include "detri/container_types.hpp"
#include "taskflow/taskflow.hpp"

#include <cstdint>
#include <cstdlib>

namespace detri
{
    struct flecs_job_slot
    {
        std::future<void> future{};
        std::atomic<bool> used{false};

        flecs_job_slot() = default;

        flecs_job_slot(flecs_job_slot&& other) noexcept
            : future(std::move(other.future))
            , used(other.used.load(std::memory_order_relaxed))
        {
            other.used.store(false, std::memory_order_relaxed);
            other.future = {};
        }

        flecs_job_slot& operator=(flecs_job_slot&& other) noexcept
        {
            if (this == &other) return *this;

            future = std::move(other.future);
            used.store(other.used.load(std::memory_order_relaxed), std::memory_order_relaxed);

            other.used.store(false, std::memory_order_relaxed);
            other.future = {};
            return *this;
        }

        flecs_job_slot(const flecs_job_slot&) = delete;
        flecs_job_slot& operator=(const flecs_job_slot&) = delete;
    };

    struct flecs_executor::impl
    {
        size_t num_threads;
        tf::Executor executor;
        vector<flecs_job_slot> job_slots;
        std::atomic<uint32_t> rr{0};

        explicit impl(size_t n)
            : num_threads{n}
            , executor{n}
        {
            job_slots.resize(num_threads);

            auto os_api = ecs_os_get_api();
            os_api.task_new_  = flecs_task_new;
            os_api.task_join_ = flecs_task_join;
            ecs_os_set_api(&os_api);
        }

        int32_t acquire_slot() noexcept
        {
            const uint32_t start = rr.fetch_add(1, std::memory_order_relaxed);
            for (uint32_t probe = 0; probe < static_cast<uint32_t>(num_threads); ++probe)
            {
                const uint32_t idx = (start + probe) % static_cast<uint32_t>(num_threads);

                bool expected = false;
                if (job_slots[idx].used.compare_exchange_strong(
                        expected, true,
                        std::memory_order_acq_rel,
                        std::memory_order_relaxed))
                {
                    return static_cast<int32_t>(idx);
                }
            }
            return -1;
        }

        void release_slot(uint32_t idx) noexcept
        {
            job_slots[idx].future = {};
            job_slots[idx].used.store(false, std::memory_order_release);
        }
    };

    flecs_executor::impl* flecs_executor::s_impl = nullptr;

    static ecs_os_thread_t encode_handle(uint32_t idx) noexcept
    {
        return static_cast<ecs_os_thread_t>(static_cast<std::uintptr_t>(idx + 1u));
    }

    static uint32_t decode_handle(ecs_os_thread_t h) noexcept
    {
        return static_cast<uint32_t>(static_cast<std::uintptr_t>(h) - 1u);
    }

    ecs_os_thread_t flecs_task_new(ecs_os_thread_callback_t callback, void* param) noexcept
    {
        auto* self = flecs_executor::s_impl;
        if (!self) return 0;

        const int32_t idx = self->acquire_slot();
        if (idx < 0)
        {
            return 0;
        }

        auto& slot = self->job_slots[static_cast<uint32_t>(idx)];

        slot.future = self->executor.async([callback, param]() {
            (void)callback(param);
        });

        return encode_handle(static_cast<uint32_t>(idx));
    }

    void* flecs_task_join(ecs_os_thread_t task) noexcept
    {
        auto* self = flecs_executor::s_impl;
        if (!self || task == 0) return nullptr;

        const uint32_t idx = decode_handle(task);
        if (idx >= self->num_threads) return nullptr;

        auto& slot = self->job_slots[idx];

        try {
            slot.future.get();
        } catch (...) {
            std::abort();
        }

        self->release_slot(idx);
        return nullptr;
    }

    flecs_executor::flecs_executor(size_t num_threads)
        : m_impl{std::make_unique<impl>(num_threads)}
    {
        if (s_impl != nullptr) std::abort();
        s_impl = m_impl.get();
    }

    flecs_executor::~flecs_executor() noexcept
    {
        if (s_impl == m_impl.get())
            s_impl = nullptr;
    }
}