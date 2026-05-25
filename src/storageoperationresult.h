#ifndef STORAGEOPERATIONRESULT_H
#define STORAGEOPERATIONRESULT_H

#include "itemidentity.h"

#include <QStringList>

#include <optional>
#include <variant>

template <class... Ts> struct Overloaded : Ts...
{
    using Ts::operator()...;
};
template <class... Ts> Overloaded(Ts...) -> Overloaded<Ts...>;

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

template <typename T, typename Outcome> struct [[nodiscard]] Result
{
    Outcome outcome;
    T snapshot;
};

struct [[nodiscard]] UpdateOutcome
{
    StorageStatus status = StorageStatus::IoError;
    StorageRef sourceStorage;
    StorageRef destinationStorage;

    bool isOk() const { return status == StorageStatus::Ok; }
};

struct [[nodiscard]] MovePreconditionFailure
{
    StorageStatus status = StorageStatus::IoError;
    StorageRef sourceStorage;
    StorageRef destinationStorage;
};

struct [[nodiscard]] DestinationCreateFailure
{
    StorageStatus status = StorageStatus::IoError;
    StorageRef sourceStorage;
    StorageRef destinationStorage;
};

struct [[nodiscard]] CrossCollectionMoveOutcome
{
    // Cross-collection moves create the destination item before removing the
    // source. They are not filesystem-atomic; rollback is best-effort and can
    // fail independently from destination creation or source removal.
    StorageStatus sourceRemoveStatus = StorageStatus::IoError;
    std::optional<StorageStatus> rollbackStatus;
    StorageRef sourceStorage;
    StorageRef destinationStorage;
    bool destinationCleanupAttempted = false;

    bool succeededAndCleanedUp() const { return sourceRemoveStatus == StorageStatus::Ok; }
};

struct [[nodiscard]] MoveOutcome
{
    // Cross-collection moves create the destination first, remove the source
    // second, then attempt best-effort rollback of the destination if source
    // removal fails. UpdateOutcome represents same-collection saves.
    using Outcome =
        std::variant<MovePreconditionFailure, UpdateOutcome, DestinationCreateFailure, CrossCollectionMoveOutcome>;

    Outcome outcome = MovePreconditionFailure{};

    static MoveOutcome preconditionFailed(StorageStatus status, const StorageRef &source, const StorageRef &destination)
    {
        MoveOutcome result;
        result.outcome = MovePreconditionFailure{status, source, destination};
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
        result.outcome = DestinationCreateFailure{status, source, destination};
        return result;
    }

    static MoveOutcome crossCollection(CrossCollectionMoveOutcome crossCollection)
    {
        MoveOutcome result;
        result.outcome = crossCollection;
        return result;
    }

    MoveStatus status() const
    {
        return std::visit(
            Overloaded{[](const UpdateOutcome &update) {
                           return update.isOk() ? MoveStatus::Ok : MoveStatus::SameCollectionFailed;
                       },
                       [](const MovePreconditionFailure &) { return MoveStatus::SameCollectionFailed; },
                       [](const DestinationCreateFailure &) { return MoveStatus::DestinationCreateFailed; },
                       [](const CrossCollectionMoveOutcome &move) {
                           if (move.sourceRemoveStatus == StorageStatus::Ok)
                           {
                               return MoveStatus::Ok;
                           }
                           return move.rollbackStatus == StorageStatus::Ok ? MoveStatus::SourceRemoveFailed
                                                                           : MoveStatus::RollbackFailed;
                       }},
            outcome);
    }

    StorageStatus storageStatus() const
    {
        return std::visit(Overloaded{[](const MovePreconditionFailure &value) { return value.status; },
                                     [](const UpdateOutcome &value) { return value.status; },
                                     [](const DestinationCreateFailure &value) { return value.status; },
                                     [](const CrossCollectionMoveOutcome &value) { return value.sourceRemoveStatus; }},
                          outcome);
    }

    StorageStatus destinationCreateStatus() const
    {
        return std::visit(Overloaded{[](const DestinationCreateFailure &value) { return value.status; },
                                     [](const CrossCollectionMoveOutcome &) { return StorageStatus::Ok; },
                                     [](const auto &value) { return value.status; }},
                          outcome);
    }

    StorageStatus sourceRemoveStatus() const
    {
        return std::visit(Overloaded{[](const CrossCollectionMoveOutcome &value) { return value.sourceRemoveStatus; },
                                     [](const auto &value) { return value.status; }},
                          outcome);
    }

    std::optional<StorageStatus> rollbackStatus() const
    {
        return std::visit(Overloaded{[](const CrossCollectionMoveOutcome &value) { return value.rollbackStatus; },
                                     [](const auto &) -> std::optional<StorageStatus> { return StorageStatus::Ok; }},
                          outcome);
    }

    StorageRef sourceStorage() const
    {
        return std::visit([](const auto &value) { return value.sourceStorage; }, outcome);
    }

    StorageRef destinationStorage() const
    {
        return std::visit([](const auto &value) { return value.destinationStorage; }, outcome);
    }

    bool destinationCleanupAttempted() const
    {
        return std::visit(
            Overloaded{[](const CrossCollectionMoveOutcome &value) { return value.destinationCleanupAttempted; },
                       [](const auto &) { return false; }},
            outcome);
    }

    bool succeededAndCleanedUp() const { return status() == MoveStatus::Ok; }

    bool isOk() const { return succeededAndCleanedUp(); }

    bool rollbackFailed() const { return status() == MoveStatus::RollbackFailed; }

    bool destinationCleanupSucceeded() const
    {
        return std::visit(Overloaded{[](const CrossCollectionMoveOutcome &value) {
                                         return value.destinationCleanupAttempted &&
                                                value.rollbackStatus == StorageStatus::Ok;
                                     },
                                     [](const auto &) { return false; }},
                          outcome);
    }
};

struct ImportResult
{
    int imported = 0;
    int failed = 0;
    StorageStatus firstFailureStatus = StorageStatus::Ok;

    bool isOk() const { return failed == 0; }

    void recordFailure(StorageStatus status)
    {
        ++failed;
        if (firstFailureStatus == StorageStatus::Ok)
        {
            firstFailureStatus = status;
        }
    }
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

template <typename T> struct [[nodiscard]] Result<T, StorageStatus>
{
    StorageStatus status = StorageStatus::IoError;
    // On successful writes, snapshot.storage contains the committed href and
    // fresh etag returned by storage, replacing any pre-write etag.
    T snapshot;

    bool isOk() const { return status == StorageStatus::Ok; }

    StorageStatus outcome() const { return status; }

    static Result ok(const T &snapshot)
    {
        Result result;
        result.status = StorageStatus::Ok;
        result.snapshot = snapshot;
        return result;
    }

    static Result fail(StorageStatus status, const T &snapshot = {})
    {
        Result result;
        result.status = status;
        result.snapshot = snapshot;
        return result;
    }
};

template <typename T> struct [[nodiscard]] Result<T, MoveOutcome>
{
    MoveOutcome move;
    T snapshot;

    bool isOk() const { return move.succeededAndCleanedUp(); }

    MoveOutcome outcome() const { return move; }

    MoveStatus status() const { return move.status(); }

    bool succeededAndCleanedUp() const { return move.succeededAndCleanedUp(); }

    static Result ok(const T &snapshot, MoveOutcome move)
    {
        Result result;
        result.move = move;
        result.snapshot = snapshot;
        return result;
    }

    static Result fail(MoveOutcome move, const T &snapshot = {})
    {
        Result result;
        result.move = move;
        result.snapshot = snapshot;
        return result;
    }
};


template <typename T> using StorageResult = Result<T, StorageStatus>;

template <typename T> using StorageMoveResult = Result<T, MoveOutcome>;

const char *storageStatusName(StorageStatus status);
const char *moveStatusName(MoveStatus status);
QString storageRefDescription(const StorageRef &storage);

#endif // STORAGEOPERATIONRESULT_H
