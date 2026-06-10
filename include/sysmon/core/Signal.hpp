#pragma once

#include <functional>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace sysmon::core {

/// @brief Лёгкий потокобезопасный механизм "сигнал/слот" (si/sd).
///
/// Издатель (например, Monitor) хранит Signal<Args...> и вызывает emit().
/// Подписчики (Logger, веб-слой, отчёты) подключают слоты через connect().
/// Это развязывает модули: ядро не знает ничего о тех, кто его слушает.
template <typename... Args>
class Signal {
public:
    using Slot = std::function<void(Args...)>;

    /// Подключить слот. Возвращает id подключения для последующего disconnect().
    std::size_t connect(Slot slot) {
        std::lock_guard<std::mutex> lock(mutex_);
        const std::size_t id = nextId_++;
        slots_.emplace(id, std::move(slot));
        return id;
    }

    void disconnect(std::size_t id) {
        std::lock_guard<std::mutex> lock(mutex_);
        slots_.erase(id);
    }

    void disconnectAll() {
        std::lock_guard<std::mutex> lock(mutex_);
        slots_.clear();
    }

    /// Разослать значение всем подключённым слотам.
    void emit(Args... args) const {
        // Копируем слоты под мьютексом, вызываем уже без него,
        // чтобы слот мог сам менять подключения, не словив дедлок.
        std::unordered_map<std::size_t, Slot> snapshot;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            snapshot = slots_;
        }
        for (const auto& [id, slot] : snapshot) {
            if (slot) {
                slot(args...);
            }
        }
    }

    std::size_t slotCount() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return slots_.size();
    }

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::size_t, Slot> slots_;
    std::size_t nextId_ = 1;
};

}  // namespace sysmon::core
