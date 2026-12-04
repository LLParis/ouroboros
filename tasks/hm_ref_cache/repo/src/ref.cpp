#include "ref.hpp"

void RefBase::release() noexcept {
    if (--strong_ != 0) return;
    WeakBlock* block = block_;
    delete this;
    if (block) drop_holder(block);
}

WeakBlock* RefBase::weak_block() {
    block_ = new WeakBlock{1, this};
    return block_;
}

void RefBase::drop_holder(WeakBlock* block) noexcept {
    if (--block->holders == 0) delete block;
}

