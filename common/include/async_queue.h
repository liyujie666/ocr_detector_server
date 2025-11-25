#pragma once

#include <mutex>
#include <condition_variable>
#include <string>
#include <atomic>
#include <stdexcept>
#include <queue>

template<typename T>
class AsyncQueue{

public:
    AsyncQueue(size_t max_capacity = 0, bool is_blocking = false)
        :m_max_capacity(max_capacity),
        m_is_blocking(is_blocking),
        m_is_stopped(false){}

    ~AsyncQueue(){
        stop();
        clear();
    }

    AsyncQueue(const AsyncQueue&) = delete;
    AsyncQueue& operator=(const AsyncQueue&) = delete;
    AsyncQueue(AsyncQueue&&) = delete;
    AsyncQueue& operator=(AsyncQueue&&) = delete;

    // 移动语义
    bool push(T&& data){
        std::unique_lock<std::mutex> locker(m_mutex);

        if(m_is_blocking && m_max_capacity > 0){
            m_not_full.wait(locker,[this](){
                return m_queue.size() < m_max_capacity || m_is_stopped;
            });
        }

        if (m_is_stopped || (!m_is_blocking && m_max_capacity > 0 && m_queue.size() >= m_max_capacity)) {
            return false;
        }

        m_queue.push(std::move(data));
        locker.unlock();
        m_not_empty.notify_all();
        return true;
    }

    bool push(T& data){
        std::unique_lock<std::mutex> locker(m_mutex);

        if(m_is_blocking && m_max_capacity > 0){
            m_not_full.wait(locker,[this](){
                return m_queue.size() < m_max_capacity || m_is_stopped;
            });
        }

        if (m_is_stopped || (!m_is_blocking && m_max_capacity > 0 && m_queue.size() >= m_max_capacity)) {
            return false;
        }

        m_queue.push(data);
        locker.unlock();
        m_not_empty.notify_all();
        return true;
    }

    bool pop(T& data){
        std::unique_lock<std::mutex> locker(m_mutex);

        if(m_is_blocking){
            m_not_empty.wait(locker,[this](){
                return !m_queue.empty() || m_is_stopped;
            });
        }

        if(m_is_stopped || m_queue.empty()){
            return false;
        }

        data = std::move(m_queue.front());
        m_queue.pop();
        locker.unlock();
        m_not_full.notify_all();
        return true;
    }

    bool front(T& data) const{
        std::lock_guard<std::mutex> lock(m_mutex);
        if(m_queue.empty()) return false;

        data = m_queue.front();
        return true;
    }

    size_t size() const{
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_queue.size();
    }

    void clear(){
        std::lock_guard<std::mutex> lock(m_mutex);
        while(!m_queue.empty()){
            m_queue.pop();
        }

        m_not_empty.notify_all();
        m_not_full.notify_all();
    }

    void stop(){
        std::lock_guard<std::mutex> lock(m_mutex);
        m_is_stopped = true;
        m_not_empty.notify_all();
        m_not_full.notify_all();
    }

    void reset(){
        std::lock_guard<std::mutex> lock(m_mutex);
        m_is_stopped = false;
        clear();
    }

    bool empty(){
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_queue.empty();
    }

private:
    std::queue<T> m_queue;               
    mutable std::mutex m_mutex;          
    std::condition_variable m_not_empty; 
    std::condition_variable m_not_full;  
    std::atomic<size_t> m_max_capacity;  
    std::atomic<bool> m_is_blocking;     
    std::atomic<bool> m_is_stopped;      

};