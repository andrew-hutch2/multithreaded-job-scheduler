#include "threadpool.h"

void ThreadPool::workerThread(int workerId) {
    {
        std::lock_guard<std::mutex> lock(outputMutex);
        //std::cout << "Worker " << workerId << " started\n";
    }
    //temporary job to be updated in while loop
    Job job(0, [](){}, Priority::LOW);
    while (jobQueue.pop(job)) {
        // Check if job was cancelled before execution
        if (job.status == JobStatus::CANCELLED) {
            jobQueue.jobCompleted(job);
            continue;
        }
        
        // Set job status to executing
        job.status = JobStatus::EXECUTING;
        
        // Execute the job function
        job.function();
        
        // Check if job was cancelled during execution
        if (jobQueue.isJobCanceled(job.id)) {
            job.status = JobStatus::CANCELLED;
        } else {
            job.status = JobStatus::COMPLETED;
        }
        
        {
            std::lock_guard<std::mutex> lock(outputMutex);
            //std::cout << "Worker " << workerId << " completed job " << job.id << " with priority " << static_cast<int>(job.priority) << "\n";
        }
        jobQueue.jobCompleted(job);
    }

    {
        std::lock_guard<std::mutex> lock(outputMutex);
        //std::cout << "Worker " << workerId << " shutting down\n";
    }
}

ThreadPool::ThreadPool(int numThreads) {
    for (int i = 0; i < numThreads; i++) {
        workers.emplace_back([this, i](){
            workerThread(i+1);
        });
    }
}

ThreadPool::~ThreadPool(){
    shutDown();
}

void ThreadPool::submit(const Job& job) {
    jobQueue.push(job);
}

void ThreadPool::submit(int jobId, std::function<void()> func, Priority priority, const std::vector<int>& dependencies){
    submit(Job(jobId, func, priority, dependencies));
}

// NEW: Fluent interface implementation
ThreadPool& ThreadPool::submitJob(int id, std::function<void()> func) {
    // Create a new job and store it
    currentJob = Job(id, std::move(func), Priority::LOW, {});
    return *this;  // Return reference to enable chaining
}

ThreadPool& ThreadPool::withPriority(Priority p) {
    // Update the priority of the current job
    currentJob.priority = p;
    return *this;  // Return reference to enable chaining
}

ThreadPool& ThreadPool::dependsOn(int jobId) {
    // Add a single dependency to the current job
    currentJob.dependencies.push_back(jobId);
    return *this;  // Return reference to enable chaining
}

ThreadPool& ThreadPool::dependsOn(const std::vector<int>& jobIds) {
    // Add multiple dependencies to the current job
    currentJob.dependencies.insert(currentJob.dependencies.end(), jobIds.begin(), jobIds.end());
    return *this;  // Return reference to enable chaining
}

void ThreadPool::execute() {
    // Set the job status based on dependencies before submitting
    currentJob.status = currentJob.dependencies.empty() ? JobStatus::READY : JobStatus::PENDING;
    
    // Submit the current job and reset for next use
    submit(currentJob);
    // Reset currentJob to default state
    currentJob = Job();
}

void ThreadPool::shutDown() {
    if (!isShutdown.exchange(true)){
        jobQueue.stop();
        for (auto& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }
}

bool ThreadPool::empty() {
    return jobQueue.empty();
}

// Cancellation methods - delegate to JobQueue
bool ThreadPool::cancelJob(int jobId) {
    return jobQueue.cancelJob(jobId);
}

void ThreadPool::cancelJobs(const std::vector<int>& jobIds) {
    jobQueue.cancelJobs(jobIds);
}

bool ThreadPool::isJobCanceled(int jobId) {
    return jobQueue.isJobCanceled(jobId);
}

JobStatus ThreadPool::getJobStatus(int jobId) {
    return jobQueue.getJobStatus(jobId);
}