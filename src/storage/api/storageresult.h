#ifndef STORAGERESULT_H
#define STORAGERESULT_H

#include "itemidentity.h"

#include <QStringList>

#include <optional>
#include <type_traits>
#include <variant>

enum class StorageStatus
{
    Ok,
    InvalidHref,
    NotFound,
    ReadOnly,
    Conflict,
    ParseError,
    Unsupported,
    IoError
};

enum class MoveStatus
{
    Ok,
    SameCollectionFailed,
    DestinationCreateFailed,
    SourceRemoveFailed,
    RollbackFailed
};

struct CollectionSaveResult
{
    StorageStatus status = StorageStatus::IoError;
    QStringList warnings;

    bool isOk() const { return status == StorageStatus::Ok; }
};

struct [[nodiscard]] UpdateOutcome
{
    StorageStatus status = StorageStatus::IoError;
    StorageRef sourceStorage;
    StorageRef destinationStorage;

    bool isOk() const { return status == StorageStatus::Ok; }
};

struct [[nodiscard]] MoveSuccess
{
    StorageRef sourceStorage;
    StorageRef destinationStorage;
};

struct [[nodiscard]] MoveDestinationCreateFailed
{
    StorageStatus status = StorageStatus::IoError;
    StorageRef sourceStorage;
    StorageRef destinationStorage;
};

struct [[nodiscard]] MoveSourceRemoveFailed
{
    StorageStatus status = StorageStatus::IoError;
    StorageRef sourceStorage;
    StorageRef destinationStorage;
};

struct [[nodiscard]] MoveRollbackFailed
{
    StorageStatus sourceStatus = StorageStatus::IoError;
    StorageStatus rollbackStatus = StorageStatus::IoError;
    StorageRef sourceStorage;
    StorageRef destinationStorage;
};

struct [[nodiscard]] MoveOutcome
{
    using Outcome =
        std::variant<UpdateOutcome, MoveSuccess, MoveDestinationCreateFailed, MoveSourceRemoveFailed, MoveRollbackFailed>;

    Outcome outcome = UpdateOutcome{};

    static MoveOutcome preconditionFailed(StorageStatus status, const StorageRef &source, const StorageRef &destination)
    {
        MoveOutcome result;
        result.outcome = UpdateOutcome{status, source, destination};
        return result;
    }

    static MoveOutcome update(UpdateOutcome update)
    {
        MoveOutcome result;
        result.outcome = update;
        return result;
    }

    static MoveOutcome
    destinationCreateFailed(StorageStatus status, const StorageRef &source, const StorageRef &destination)
    {
        MoveOutcome result;
        result.outcome = MoveDestinationCreateFailed{status, source, destination};
        return result;
    }

    static MoveOutcome crossCollection(const StorageRef &source,
                                       const StorageRef &destination,
                                       StorageStatus sourceRemoveStatus,
                                       bool destinationCleanupAttempted = false,
                                       std::optional<StorageStatus> rollbackStatus = std::nullopt)
    {
        MoveOutcome result;
        if (sourceRemoveStatus == StorageStatus::Ok)
        {
            result.outcome = MoveSuccess{source, destination};
        }
        else if (destinationCleanupAttempted && rollbackStatus != StorageStatus::Ok)
        {
            result.outcome =
                MoveRollbackFailed{sourceRemoveStatus, rollbackStatus.value_or(StorageStatus::IoError), source, destination};
        }
        else
        {
            result.outcome = MoveSourceRemoveFailed{sourceRemoveStatus, source, destination};
        }
        return result;
    }

    MoveStatus status() const
    {
        return std::visit(
            [](const auto &value) {
                using Value = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<Value, UpdateOutcome>)
                {
                    return value.isOk() ? MoveStatus::Ok : MoveStatus::SameCollectionFailed;
                }
                else if constexpr (std::is_same_v<Value, MoveSuccess>)
                {
                    return MoveStatus::Ok;
                }
                else if constexpr (std::is_same_v<Value, MoveDestinationCreateFailed>)
                {
                    return MoveStatus::DestinationCreateFailed;
                }
                else if constexpr (std::is_same_v<Value, MoveSourceRemoveFailed>)
                {
                    return MoveStatus::SourceRemoveFailed;
                }
                else
                {
                    return MoveStatus::RollbackFailed;
                }
            },
            outcome);
    }

    StorageStatus storageStatus() const
    {
        return std::visit(
            [](const auto &value) {
                using Value = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<Value, UpdateOutcome> || std::is_same_v<Value, MoveDestinationCreateFailed> ||
                              std::is_same_v<Value, MoveSourceRemoveFailed>)
                {
                    return value.status;
                }
                else if constexpr (std::is_same_v<Value, MoveRollbackFailed>)
                {
                    return value.sourceStatus;
                }
                else
                {
                    return StorageStatus::Ok;
                }
            },
            outcome);
    }

    StorageStatus destinationCreateStatus() const
    {
        return std::holds_alternative<MoveDestinationCreateFailed>(outcome) ? storageStatus() : StorageStatus::Ok;
    }

    StorageStatus sourceRemoveStatus() const
    {
        if (const auto *value = std::get_if<MoveSourceRemoveFailed>(&outcome))
        {
            return value->status;
        }
        if (const auto *value = std::get_if<MoveRollbackFailed>(&outcome))
        {
            return value->sourceStatus;
        }
        return status() == MoveStatus::SameCollectionFailed ? storageStatus() : StorageStatus::Ok;
    }

    std::optional<StorageStatus> rollbackStatus() const
    {
        if (const auto *value = std::get_if<MoveRollbackFailed>(&outcome))
        {
            return value->rollbackStatus;
        }
        if (std::holds_alternative<MoveSourceRemoveFailed>(outcome))
        {
            return StorageStatus::Ok;
        }
        return std::nullopt;
    }

    StorageRef sourceStorage() const
    {
        return std::visit(
            [](const auto &value) {
                if constexpr (std::is_same_v<std::decay_t<decltype(value)>, UpdateOutcome>)
                {
                    return value.sourceStorage;
                }
                else
                {
                    return value.sourceStorage;
                }
            },
            outcome);
    }

    StorageRef destinationStorage() const
    {
        return std::visit(
            [](const auto &value) {
                if constexpr (std::is_same_v<std::decay_t<decltype(value)>, UpdateOutcome>)
                {
                    return value.destinationStorage;
                }
                else
                {
                    return value.destinationStorage;
                }
            },
            outcome);
    }

    bool destinationCleanupAttempted() const
    {
        return std::holds_alternative<MoveSourceRemoveFailed>(outcome) ||
               std::holds_alternative<MoveRollbackFailed>(outcome);
    }

    bool succeededAndCleanedUp() const { return status() == MoveStatus::Ok; }

    bool isOk() const { return succeededAndCleanedUp(); }

    bool rollbackFailed() const { return status() == MoveStatus::RollbackFailed; }

    bool destinationCleanupSucceeded() const { return std::holds_alternative<MoveSourceRemoveFailed>(outcome); }
};

struct ReadFailure
{
    StorageRef storage;
    StorageStatus status = StorageStatus::Ok;

    bool isFailure() const { return status != StorageStatus::Ok; }
};

template <typename T> struct [[nodiscard]] ReadResult
{
    T object;
    StorageStatus status = StorageStatus::NotFound;

    bool isOk() const { return status == StorageStatus::Ok; }
};

template <typename T> struct [[nodiscard]] StorageResult
{
    StorageStatus status = StorageStatus::IoError;
    // On successful writes, snapshot.storage contains the committed href and
    // fresh etag returned by storage, replacing any pre-write etag.
    T snapshot;

    bool isOk() const { return status == StorageStatus::Ok; }

    static StorageResult ok(const T &snapshot)
    {
        StorageResult result;
        result.status = StorageStatus::Ok;
        result.snapshot = snapshot;
        return result;
    }

    static StorageResult fail(StorageStatus status, const T &snapshot = {})
    {
        StorageResult result;
        result.status = status;
        result.snapshot = snapshot;
        return result;
    }
};

template <typename T> struct [[nodiscard]] StorageMoveResult
{
    MoveOutcome move;
    T snapshot;

    bool isOk() const { return move.succeededAndCleanedUp(); }

    MoveStatus status() const { return move.status(); }

    bool succeededAndCleanedUp() const { return move.succeededAndCleanedUp(); }

    static StorageMoveResult ok(const T &snapshot, MoveOutcome move)
    {
        StorageMoveResult result;
        result.move = move;
        result.snapshot = snapshot;
        return result;
    }

    static StorageMoveResult fail(MoveOutcome move, const T &snapshot = {})
    {
        StorageMoveResult result;
        result.move = move;
        result.snapshot = snapshot;
        return result;
    }
};

const char *storageStatusName(StorageStatus status);
const char *moveStatusName(MoveStatus status);
QString storageRefDescription(const StorageRef &storage);

#endif // STORAGERESULT_H
