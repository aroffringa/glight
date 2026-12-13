#ifndef GUI_WINDOW_LIST_H_
#define GUI_WINDOW_LIST_H_

#include <gtkmm/window.h>

#include <algorithm>
#include <memory>
#include <vector>

#include "theatre/forwards.h"

namespace glight::gui {

template <std::derived_from<Gtk::Window> T>
class ObjectWindowList {
 public:
  void Add(std::unique_ptr<T> window) {
    T *window_ptr = window.get();
    window_ptr->signal_close_request().connect(
        [&, window_ptr]() {
          onHideWindow(window_ptr);
          // Make sure that no other handlers are called
          return true;
        },
        false);
    list_.emplace_back(std::move(window));
  }

  const std::vector<std::unique_ptr<T>> &List() const { return list_; }

  T *GetOpenWindow(theatre::FolderObject &object) const {
    auto iter = std::find_if(
        list_.begin(), list_.end(),
        [&object](const std::unique_ptr<T> &window) { return &window->GetObject() == &object; });
    if (iter == list_.end())
      return nullptr;
    else
      return iter->get();
  }

 private:
  void onHideWindow(T *window) {
    auto iter = std::find_if(list_.begin(), list_.end(), [window](const std::unique_ptr<T> &item) {
      return item.get() == window;
    });
    if (iter != list_.end()) {
      // This may cause self move assignment of the pointer, but that is allowed.
      *iter = std::move(list_.back());
      list_.pop_back();
    }
  }

  std::vector<std::unique_ptr<T>> list_;
};

}  // namespace glight::gui

#endif
