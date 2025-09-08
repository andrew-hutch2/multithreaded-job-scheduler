# Multithreaded Job Scheduler

A high-performance, thread-safe job scheduler implementation in C++ that supports priority-based execution, dependency management, and job cancellation. This project demonstrates advanced multithreading concepts, efficient data structure usage, and performance optimization techniques.

## Project Overview

This job scheduler was designed to handle complex workloads with dependencies while maintaining high performance and thread safety. The implementation focuses on efficient data structures, minimal lock contention, and optimal resource utilization.

### Key Features

- **Priority-based Job Execution**: Jobs are executed based on priority levels (LOW, MEDIUM, HIGH)
- **Dependency Management**: Jobs can depend on other jobs and will only execute when dependencies are satisfied
- **Job Cancellation**: Support for cancelling individual jobs or cascading cancellation of dependent jobs
- **Thread-safe Operations**: All operations are thread-safe with minimal lock contention
- **Fluent Interface**: Modern C++ fluent interface for easy job submission
- **Performance Optimized**: Uses efficient data structures and algorithms for optimal performance

## Architecture & Design Decisions

### Data Structure Choices

#### **std::multiset for Job Queue**
**Why multiset over priority_queue?**
- **Priority Queue**: O(log n) push/pop, but **O(n) removal** (requires heap reconstruction)
- **Multiset**: O(log n) push/pop, and **O(log n) removal** (efficient tree-based removal)
- **Trade-off**: Slightly more memory overhead, but dramatically better cancellation performance
- **Result**: Job cancellation went from O(n) to O(log n), crucial for large job queues

#### **std::unordered_map for Pending Jobs**
**Why unordered_map?**
- **Fast O(1) lookup** for dependency resolution
- **Efficient insertion/deletion** when jobs become ready
- **Memory efficient** for sparse job IDs
- **Better than std::map** for this use case (no need for ordering)

#### **std::atomic for Counters**
**Why atomic variables?**
- **jobsInExecution**: Prevents race conditions in empty() checks
- **shouldStop**: Thread-safe shutdown signaling
- **Lock-free operations** reduce contention

### Thread Safety Strategy

#### **Fine-grained Locking**
- **Separate mutexes** for different data structures (queue, pending, completed)
- **Minimal lock scope** to reduce contention
- **Condition variables** for efficient waiting

#### **Lock Ordering**
- **Consistent lock ordering** to prevent deadlocks
- **Separate scopes** for different mutexes when possible
- **RAII locks** (lock_guard, unique_lock) for exception safety

## File Structure & Implementation Details

### Core Components

#### **src/job.h**
**Purpose**: Defines the Job structure and JobQueue class interface

**Key Elements**:
- **Job struct**: Contains ID, function, priority, dependencies, and status
- **JobCompare struct**: Custom comparator for multiset (const operator() for STL compliance)
- **JobQueue class**: Thread-safe job management with three main containers:
  - `std::multiset<Job, JobCompare> jobs` - Ready-to-execute jobs (priority-ordered)
  - `std::unordered_map<int, Job> pendingJobs` - Jobs waiting for dependencies
  - `std::unordered_map<int, Job> completedJobs` - Completed/cancelled jobs

**Design Decisions**:
- **Status enum**: Tracks job lifecycle (PENDING, READY, EXECUTING, COMPLETED, CANCELLED)
- **Move semantics**: Efficient job copying with move constructors/assignment

#### **src/job.cpp**
**Purpose**: Implements JobQueue functionality with thread-safe operations

**Key Methods**:
- **push()**: Smart job routing based on dependencies
- **pop()**: Efficient job retrieval with condition variable waiting
- **jobCompleted()**: Dependency resolution and ready job promotion
- **removeFromQueue()**: O(log n) job cancellation using multiset
- **cancelJob()**: Comprehensive cancellation with cascading effects

**Performance Optimizations**:
- **Condition variables**: Efficient thread waiting instead of busy-waiting
- **Move semantics**: Minimize copying of job objects
- **Efficient dependency resolution**: Direct vector manipulation instead of counters

#### **src/threadpool.h**
**Purpose**: ThreadPool class interface with both traditional and fluent APIs

**Key Features**:
- **Traditional interface**: submit() methods for direct job submission
- **Fluent interface**: Method chaining for readable job creation
- **Cancellation support**: Delegates to JobQueue for thread-safe cancellation
- **RAII design**: Automatic cleanup in destructor

#### **src/threadpool.cpp**
**Purpose**: ThreadPool implementation with worker thread management

**Key Components**:
- **Worker threads**: Continuous job processing with cancellation checks
- **Fluent interface**: submitJob() → withPriority() → dependsOn() → execute()
- **Status tracking**: Real-time job status monitoring
- **Graceful shutdown**: Proper thread cleanup and resource management

**Worker Thread Logic**:
```cpp
while (jobQueue.pop(job)) {
    if (job.status == JobStatus::CANCELLED) continue;
    job.status = JobStatus::EXECUTING;
    job.function();  // Execute the actual work
    job.status = JobStatus::COMPLETED;
    jobQueue.jobCompleted(job);  // Trigger dependency resolution
}
```

### Test Suite

#### **tests/test1.cpp**
**Purpose**: Comprehensive test suite covering all functionality

**Test Categories**:
- **Basic functionality**: Job submission, execution, completion
- **Dependency management**: Simple and complex dependency chains
- **Priority handling**: Priority-based execution order
- **Cancellation**: Individual and cascading job cancellation
- **Fluent interface**: Modern C++ API testing
- **Concurrency**: Thread safety and race condition testing
- **Edge cases**: Circular dependencies, empty queues, shutdown scenarios

#### **tests/comparisonTest.cpp**
**Purpose**: Performance benchmarking and scalability analysis

**Benchmark Workloads**:
- **Matrix Multiplication**: CPU-intensive, memory-bound workload
- **Prime Sieve**: CPU-intensive, cache-friendly workload  
- **Fibonacci**: Lightweight computation (tests overhead)
- **Mandelbrot Set**: CPU-intensive, mathematical workload

**Performance Metrics**:
- **Execution time**: Single-threaded vs multi-threaded
- **Speedup**: Parallel efficiency calculation
- **Scalability**: Performance across different thread counts
- **Efficiency**: Resource utilization analysis

## Performance Analysis

### Thread Count Optimization

**Key Finding**: 8 threads consistently outperforms 16 threads

**Reasons**:
1. **CPU Core Limitation**: System has 8 physical cores, 16 threads cause context switching
2. **Memory Bandwidth**: 16 threads create memory bus contention
3. **Cache Performance**: More threads = more cache misses and pollution
4. **Lock Contention**: Increased mutex competition with more threads

**Optimal Configuration**: 8 threads (matches hardware concurrency)

### Data Structure Performance

**Before (priority_queue)**:
- Push: O(log n)
- Pop: O(log n)  
- Remove: **O(n)** - Major bottleneck for cancellation

**After (multiset)**:
- Push: O(log n)
- Pop: O(log n)
- Remove: **O(log n)** - Dramatic improvement for cancellation

**Memory Trade-off**: Slightly higher memory usage for significantly better cancellation performance

## Usage Examples

### Traditional Interface
```cpp
ThreadPool pool(8);

// Submit a high-priority job
pool.submit(1, []() { /* work */ }, Priority::HIGH);

// Submit job with dependencies
std::vector<int> deps = {1, 2};
pool.submit(3, []() { /* work */ }, Priority::MEDIUM, deps);
```

### Fluent Interface
```cpp
ThreadPool pool(8);

// Chain method calls for readable job creation
pool.submitJob(1, []() { /* work */ })
    .withPriority(Priority::HIGH)
    .dependsOn(2)
    .dependsOn({3, 4})
    .execute();
```

### Job Cancellation
```cpp
// Cancel individual job
pool.cancelJob(1);

// Cancel multiple jobs
std::vector<int> jobsToCancel = {1, 2, 3};
pool.cancelJobs(jobsToCancel);

// Check job status
JobStatus status = pool.getJobStatus(1);
```

## Compilation & Building

```bash
# Compile the project
g++ -std=c++17 -O2 -pthread src/*.cpp -o scheduler

# Run tests
g++ -std=c++17 -O2 -pthread src/*.cpp tests/test1.cpp -o tester
./tester

# Run performance benchmarks
g++ -std=c++17 -O2 -pthread src/*.cpp tests/comparisonTest.cpp -o comparisonTest
./comparisonTest
```

## Key Learnings & Optimizations

### 1. **Data Structure Selection**
- **Multiset vs Priority Queue**: Trade memory for O(log n) removal
- **Unordered_map vs Map**: Use unordered_map for O(1) lookups when ordering isn't needed
- **Atomic variables**: Lock-free operations for simple counters

### 2. **Thread Safety Patterns**
- **Fine-grained locking**: Separate mutexes for different data structures
- **Condition variables**: Efficient waiting instead of busy-waiting
- **RAII locks**: Exception-safe resource management

### 3. **Performance Optimization**
- **Move semantics**: Minimize object copying
- **Lock scope minimization**: Reduce contention time
- **Efficient algorithms**: O(log n) operations where possible

### 4. **API Design**
- **Fluent interface**: Modern C++ method chaining
- **RAII design**: Automatic resource cleanup
- **Exception safety**: Proper error handling and cleanup

## Future Enhancements

- **Work stealing**: Load balancing across worker threads
- **Job persistence**: Save/restore job state
- **Metrics collection**: Detailed performance monitoring
- **Dynamic thread scaling**: Adjust thread count based on workload
- **Job priorities**: More granular priority levels
- **Time-based scheduling**: Delayed job execution

## Conclusion

This project demonstrates the importance of choosing the right data structures for specific use cases. The switch from `std::priority_queue` to `std::multiset` dramatically improved cancellation performance while maintaining the same push/pop efficiency. The implementation showcases modern C++ features, thread safety patterns, and performance optimization techniques essential for high-performance concurrent systems.

The comprehensive test suite ensures reliability, while the performance benchmarks provide insights into optimal thread count configuration and scalability characteristics.
