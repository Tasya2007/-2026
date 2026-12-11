// Кольцевой буфер фиксированной ёмкости с ручным управлением памятью.
// Хранит последние N элементов: самые старые вытесняются новыми.
#pragma once

#include <cstddef>
#include <utility>
#include <vector>

#include "core/errors.hpp"

namespace post::core {

template <typename T>
class RingBuffer {
public:
    explicit RingBuffer(std::size_t capacity)
        : capacity_(capacity == 0 ? 1 : capacity), data_(new T[capacity_]) {}

    // Правило пяти: класс владеет массивом, созданным через new[].
    RingBuffer(const RingBuffer& other)
        : capacity_(other.capacity_),
          data_(new T[other.capacity_]),
          head_(other.head_),
          size_(other.size_) {
        for (std::size_t i = 0; i < capacity_; ++i) {
            data_[i] = other.data_[i];
        }
    }

    RingBuffer(RingBuffer&& other) noexcept
        : capacity_(other.capacity_),
          data_(other.data_),
          head_(other.head_),
          size_(other.size_) {
        other.data_ = nullptr;
        other.size_ = 0;
    }

    RingBuffer& operator=(const RingBuffer& other) {
        if (this != &other) {
            RingBuffer copy(other);
            swap(copy);
        }
        return *this;
    }

    RingBuffer& operator=(RingBuffer&& other) noexcept {
        if (this != &other) {
            delete[] data_;
            capacity_ = other.capacity_;
            data_ = other.data_;
            head_ = other.head_;
            size_ = other.size_;
            other.data_ = nullptr;
            other.size_ = 0;
        }
        return *this;
    }

    ~RingBuffer() { delete[] data_; }

    void push(T value) {
        data_[(head_ + size_) % capacity_] = std::move(value);
        if (size_ < capacity_) {
            ++size_;
        } else {
            head_ = (head_ + 1) % capacity_;  // самый старый элемент вытеснен
        }
    }

    // Элемент по номеру: 0 – самый старый из сохранённых.
    const T& at(std::size_t index) const {
        if (index >= size_) {
            throw ValidationError("Индекс за пределами буфера");
        }
        return data_[(head_ + index) % capacity_];
    }

    const T& operator[](std::size_t index) const { return at(index); }

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return capacity_; }
    bool empty() const noexcept { return size_ == 0; }

    void clear() noexcept {
        head_ = 0;
        size_ = 0;
    }

    std::vector<T> toVector() const {
        std::vector<T> result;
        result.reserve(size_);
        for (std::size_t i = 0; i < size_; ++i) {
            result.push_back(at(i));
        }
        return result;
    }

    void swap(RingBuffer& other) noexcept {
        std::swap(capacity_, other.capacity_);
        std::swap(data_, other.data_);
        std::swap(head_, other.head_);
        std::swap(size_, other.size_);
    }

private:
    std::size_t capacity_;
    T* data_;
    std::size_t head_ = 0;
    std::size_t size_ = 0;
};

}  // namespace post::core
