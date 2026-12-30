#pragma once
#include "ti2_modern_chorus_graph.hpp"
#include <memory>

namespace virion::ti2::modern_chorus {
// Setup owns both retained and transaction-scratch graphs. Rendering stages
// exclusively into preallocated storage and never publishes heap writes until
// the enclosing original-vector transaction commits.
class Owner final {
public:
 Owner()=default;
 Owner(const Owner& other){if(other.graph_){graph_=std::make_unique<Graph>(*other.graph_);scratch_=std::make_unique<Graph>(*other.graph_);}}
 Owner& operator=(const Owner& other){if(this!=&other){Owner next(other);swap(next);}return *this;}
 Owner(Owner&&)=default;Owner& operator=(Owner&&)=default;
 bool restore(const Program& program,const Snapshot& actual){auto next=std::make_unique<Graph>();if(!next->restore(program,actual))return false;auto scratch=std::make_unique<Graph>();graph_=std::move(next);scratch_=std::move(scratch);staged_=false;return true;}
 Status stage(const Resources& resources,Context& actual,Audio& audio)noexcept{staged_=false;if(!graph_||!scratch_)return Status::uninitialized;Audio result;const auto status=graph_->process(*scratch_,resources,actual,audio,result);if(status==Status::applied){audio=result;staged_=true;}return status;}
 void commit()noexcept{if(staged_){scratch_->commit();graph_.swap(scratch_);staged_=false;}}
 bool refreshOwnedMemory(const resource_completion::HeapWords& actual)noexcept{return graph_&&!staged_&&graph_->refreshOwnedMemory(actual);}
 const Graph* graph()const noexcept{return graph_.get();}
 const Graph* stagedGraph()const noexcept{return staged_?scratch_.get():nullptr;}
 void swap(Owner& other)noexcept{graph_.swap(other.graph_);scratch_.swap(other.scratch_);std::swap(staged_,other.staged_);}
private:
 std::unique_ptr<Graph> graph_,scratch_;bool staged_=false;
};
} // namespace virion::ti2::modern_chorus
