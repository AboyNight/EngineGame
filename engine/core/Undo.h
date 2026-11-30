// AETHER ENGINE - undo/redo command stack
#pragma once

#include <memory>
#include <string>
#include <vector>
#include <functional>

namespace aether {

class Command {
public:
    virtual ~Command() = default;
    virtual void undo() = 0;
    virtual void redo() = 0;
    virtual std::string label() const = 0;
};

class UndoStack {
public:
    void execute(std::unique_ptr<Command> cmd) {
        cmd->redo();
        undoStack_.push_back(std::move(cmd));
        redoStack_.clear();
        if (undoStack_.size() > 256) undoStack_.erase(undoStack_.begin());
        onChanged_();
    }
    // Push an already-applied change (e.g. live drag) without re-doing it.
    void pushApplied(std::unique_ptr<Command> cmd) {
        undoStack_.push_back(std::move(cmd));
        redoStack_.clear();
        if (undoStack_.size() > 256) undoStack_.erase(undoStack_.begin());
        onChanged_();
    }
    void setRedo() {
        if (undoStack_.empty()) return;
        auto cmd = std::move(undoStack_.back());
        undoStack_.pop_back();
        cmd->undo();
        redoStack_.push_back(std::move(cmd));
        onChanged_();
    }
    void setUndo() {
        if (redoStack_.empty()) return;
        auto cmd = std::move(redoStack_.back());
        redoStack_.pop_back();
        cmd->redo();
        undoStack_.push_back(std::move(cmd));
        onChanged_();
    }
    bool canUndo() const { return !undoStack_.empty(); }
    bool canRedo() const { return !redoStack_.empty(); }
    void setOnChanged(std::function<void()> fn) { onChanged_ = std::move(fn); }

private:
    std::vector<std::unique_ptr<Command>> undoStack_;
    std::vector<std::unique_ptr<Command>> redoStack_;
    std::function<void()> onChanged_ = [] {};
};

} // namespace aether
