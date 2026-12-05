#ifndef CTHREAD_H_
#define CTHREAD_H_

#include <thread>
#include <atomic>

class cThread {
private:
	std::thread th;
	std::atomic<bool> m_bCancel;
	void* m_BeginThreadParam;

protected:
	virtual void OnThread(void*) = 0;

public:
	cThread() : m_bCancel(false), m_BeginThreadParam(nullptr) {}
	virtual ~cThread() {
		Cancel();
		Waiting();
	}

	bool BeginThread(void* param = nullptr) {
		if (th.joinable()) return false;
		m_bCancel.store(false);
		m_BeginThreadParam = param;
		th = std::thread([this]() {
			this->OnThread(this->m_BeginThreadParam);
		});
		return true;
	}

	bool Waiting() {
		if (th.joinable()) {
			th.join();
		}
		return true;
	}

	void Cancel() {
		m_bCancel.store(true);
	}

	bool IsCancel() {
		return m_bCancel.load();
	}

	void yield() {
		std::this_thread::yield();
	}
};

#endif // CTHREAD_H_
