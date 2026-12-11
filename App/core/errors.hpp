// Собственные классы исключений приложения.
#pragma once

#include <stdexcept>
#include <string>

namespace post::core {

// Базовый класс всех исключений приложения.
class PostError : public std::runtime_error {
public:
    explicit PostError(const std::string& message, int code = 1)
        : std::runtime_error(message), code_(code) {}

    int code() const noexcept { return code_; }

    // Название вида ошибки для вывода пользователю; переопределяется.
    virtual const char* category() const noexcept { return "Ошибка"; }

private:
    int code_;
};

// Неверные данные пользователя.
class ValidationError : public PostError {
public:
    explicit ValidationError(const std::string& message) : PostError(message, 2) {}
    const char* category() const noexcept override { return "Ошибка ввода"; }
};

// Запись не найдена.
class NotFoundError : public PostError {
public:
    explicit NotFoundError(const std::string& message) : PostError(message, 3) {}
    const char* category() const noexcept override { return "Не найдено"; }
};

// Нет права на операцию или неверный пароль.
class AccessError : public PostError {
public:
    explicit AccessError(const std::string& message) : PostError(message, 4) {}
    const char* category() const noexcept override { return "Доступ закрыт"; }
};

// Действие противоречит текущему состоянию данных.
class ConflictError : public PostError {
public:
    explicit ConflictError(const std::string& message) : PostError(message, 5) {}
    const char* category() const noexcept override { return "Конфликт данных"; }
};

// Сбой при работе с файлами.
class StorageError : public PostError {
public:
    explicit StorageError(const std::string& message) : PostError(message, 6) {}
    const char* category() const noexcept override { return "Ошибка файлов"; }
};

// Входной поток закрыт: программа должна сохранить данные и завершиться.
class InputClosed : public PostError {
public:
    InputClosed() : PostError("Входной поток закрыт", 7) {}
    const char* category() const noexcept override { return "Ввод завершён"; }
};

// Пользователь ввёл «/» и отказался от действия.
class OperationCancelled : public PostError {
public:
    OperationCancelled() : PostError("Действие отменено", 8) {}
    const char* category() const noexcept override { return "Отмена"; }
};

}  // namespace post::core
